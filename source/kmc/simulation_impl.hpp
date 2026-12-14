#pragma once
#include <utility>
#include <algorithm>
#include <bit>
#include <cassert>
#include <cstddef>
#include <ranges>
#include <stdexcept>
#include <stop_token>
#include "utility/timer.h"

#include <cmath>

namespace kmc
{
    template <class Model_>
    Simulation<Model_>::Simulation(Setup const& setup, lattice::SharedGeometry geometry)
        : simulation::Base{ setup.seed },
          microstate_{ setup.create_microstate(rng_, std::move(geometry)) },
          model_{ setup.model }
    {
        const auto site_count{ microstate_.geometry().size() };
        constexpr auto block_size{ std::size_t{ 1 } << rate_tree::base_level };
        rate_tree_ = rate_tree::make_entry(site_count);
        source_eligible_.resize(site_count);
        updates_.site_queued.resize(site_count);
        updates_.block_queued.resize((site_count + block_size - 1) / block_size);
        slot_storage_.resize(site_count);
        model_.kinetics().resize_classes(model_.kinetics().number_keys());
        class_counts_.resize(model_.kinetics().kinetic_classes().size());

        update_all_rates();
    }

    template <class Model_>
    bool Simulation<Model_>::iterate(std::span<EventObserver* const> accepted,
        std::span<EventObserver* const> rejected, std::span<EventObserver* const> processed)
    {
        const auto total_rate{ rate_tree_->rate_sum() };
        total_rate.validate();
        if (total_rate == Rate{})
            return false;

        const auto escape_time{ 1u / total_rate };
        const auto increment{ -physics::log1p(-rng_.probability()) * escape_time };
        time_ += increment;

        auto const selection{ select_event_slot(total_rate) };
        std::optional<lattice::NeighborRange> source_neighbors;
        auto record{model_.processes().make_record(selection.slot, selection.source,
            microstate_, selection.class_key, source_neighbors)};

        if (record.outcome == event::Outcome::accepted)
        {
            for (auto* observer : accepted)
                observer->observe_selected(record);
            record_attempt(true);

            execute_event(selection, record, source_neighbors);

            for (auto* observer : processed)
                observer->observe_processed(record);
        }
        else if (record.outcome == event::Outcome::rejected)
        {
            for (auto* observer : rejected)
                observer->observe_selected(record);
            record_attempt(false);
        }

        return true;
    }

    template <class Model_>
    void Simulation<Model_>::execute_event(Selection const& selection, event::Record const& record,
        std::optional<lattice::NeighborRange> const& source_neighbors)
    {
        // Resolve immutable stencils only for accepted event endpoints.
        if constexpr (Model::invalidation_hops > 0)
        {
            std::array<lattice::NeighborRange, event::Location::capacity> neighborhoods;
            const auto sites{ record.sites() };
            neighborhoods[0] = source_neighbors ? *source_neighbors :
                microstate_.geometry().neighbors(sites[0]);
            for (std::size_t endpoint{ 1 }; endpoint < sites.size(); ++endpoint)
                neighborhoods[endpoint] = microstate_.geometry().neighbors(sites[endpoint]);
            const auto resolved{ std::span{ neighborhoods }.first(sites.size()) };
            model_.processes().execute(selection.slot, record.location(), microstate_, resolved);
            update_affected_rates(record, resolved);
        }
        else
        {
            model_.processes().execute(selection.slot, record.location(), microstate_);
            update_affected_rates(record, {});
        }
    }

    template <class Model_>
    typename Simulation<Model_>::Selection
    Simulation<Model_>::select_event_slot(Rate total_rate)
    {
        Rate selected_rate{ total_rate * rng_.fraction() };
        const auto block{ rate_tree_->index(selected_rate) };
        constexpr auto block_size{ std::size_t{ 1 } << rate_tree::base_level };
        assert(block < source_eligible_.size());
        const auto count{ std::min(block_size, source_eligible_.size() - block) };
        const auto site_index{ block + rate_tree::select_interval(
            selected_rate, count, [&](std::size_t i) { return site_rate(block + i); }) };

        const auto selected{slot_storage_.select(site_index, selected_rate,
            model_.kinetics().kinetic_classes())};
        return { site_index, selected.slot, selected.key };
    }

    template <class Model_>
    void Simulation<Model_>::update_affected_rates(event::Record const& record,
        std::span<lattice::NeighborRange const> neighborhoods)
    {
        updates_.clear();
        update_affected_sites(record.sites(), neighborhoods);
        update_affected_blocks();

        if (not updates_.classes.empty())
            finish_class_changes();
    }

    template <class Model_>
    void Simulation<Model_>::update_affected_sites(std::span<lattice::Index const> sites,
        std::span<lattice::NeighborRange const> neighborhoods)
    {
        auto update_site = [&]<std::size_t shell>(lattice::Index site) {
            std::optional<lattice::NeighborRange> neighbors;
            for (std::size_t endpoint{}; endpoint < neighborhoods.size(); ++endpoint)
                if (site == sites[endpoint])
                {
                    neighbors = neighborhoods[endpoint];
                    break;
                }
            update_site_rate<shell>(site, neighbors);
        };

        if constexpr (not partial_invalidation and Model::uniform_invalidation and Model::invalidation_hops <= 1)
        {
            // Traversal order determines class registration and floating-point summation order.
            for (std::size_t endpoint{}; endpoint < sites.size(); ++endpoint)
            {
                if constexpr (Model::invalidation_hops > 0)
                    for (auto neighbor : neighborhoods[endpoint])
                        collect_affected_site(neighbor);
                collect_affected_site(sites[endpoint]);
            }

            for (auto site : updates_.sites)
                update_site.template operator()<0>(site);
        }
        else
        {
            [[maybe_unused]] const auto shell_ends{ collect_affected_shells(sites, neighborhoods) };
            if constexpr (Model::uniform_invalidation and not partial_invalidation)
            {
                for (auto site : updates_.sites)
                    update_site.template operator()<0>(site);
            }
            else
            {
                // Compile one reclassification path per shell.
                auto update_shell = [&]<std::size_t shell>() {
                    const auto begin{ shell == 0 ? 0 : shell_ends[shell - 1] };
                    const auto end{ shell_ends[shell] };
                    if constexpr (partial_invalidation)
                        // Outside-in: remove the entire current shell so the
                        // existing flags identify precisely the inner shells.
                        for (auto i{ begin }; i < end; ++i)
                            updates_.site_queued[updates_.sites[i]] = false;
                    for (auto i{ begin }; i < end; ++i)
                        update_site.template operator()<shell>(updates_.sites[i]);
                };
                [&]<std::size_t... shells>(std::index_sequence<shells...>) {
                    (update_shell.template operator()<partial_invalidation ?
                        Model::invalidation_hops - shells : shells>(), ...);
                }(std::make_index_sequence<Model::invalidation_hops + 1>{});
            }
        }
    }

    template <class Model_>
    void Simulation<Model_>::update_affected_blocks()
    {
        if (updates_.blocks.size() > 1)
            std::ranges::sort(updates_.blocks, {}, &rate_tree::BlockUpdate::index);
        for (auto& update : updates_.blocks)
        {
            update.rate = block_rate(update.index);
            updates_.block_queued[update.index >> rate_tree::base_level] = false;
        }
        rate_tree_->update_rates(updates_.blocks);
    }

    template <class Model_>
    void Simulation<Model_>::collect_affected_site(lattice::Index index)
    {
        if (not updates_.site_queued[index])
            updates_.queue_site(index);
    }

    template <class Model_>
    auto Simulation<Model_>::collect_affected_shells(std::span<lattice::Index const> sites,
        std::span<lattice::NeighborRange const> neighborhoods)
    {
        std::array<std::size_t, Model::invalidation_hops + 1> shell_ends{};
        for (auto site : sites)
            collect_affected_site(site);
        shell_ends[0] = updates_.sites.size();

        if constexpr (Model::invalidation_hops > 0)
        {
            // Seed all endpoints before expanding any of them, so the first
            // visit is always at the minimum distance from the changed sites.
            for (auto neighbors : neighborhoods)
                for (auto neighbor : neighbors)
                    collect_affected_site(neighbor);
            shell_ends[1] = updates_.sites.size();

            for (std::size_t shell{ 2 }; shell <= Model::invalidation_hops; ++shell)
            {
                for (auto i{ shell_ends[shell - 2] }; i < shell_ends[shell - 1]; ++i)
                {
                    const auto site{ updates_.sites[i] };
                    for (auto neighbor : microstate_.geometry().neighbors(site))
                        collect_affected_site(neighbor);
                }
                shell_ends[shell] = updates_.sites.size();
            }
        }
        return shell_ends;
    }

    template <class Model_>
    template <std::size_t shell>
    void Simulation<Model_>::update_site_rate(lattice::Index index,
        std::optional<lattice::NeighborRange> neighbors)
    {
        const auto old_rate{ site_rate(index) };
        const auto new_rate{ update_site_classes<shell>(index, neighbors) };

        if (new_rate != old_rate)
            updates_.queue_block(index);
        if constexpr (not partial_invalidation)
            updates_.site_queued[index] = false;
    }

    template <class Model_>
    template <std::size_t shell>
    Rate Simulation<Model_>::update_site_classes(lattice::Index index,
        std::optional<lattice::NeighborRange> neighbors)
    {
        const auto site{ microstate_.site(index) };
        const bool was_eligible{ source_eligible_[index] };
        bool is_candidate{};
        Rate total{};
        std::optional<std::uint64_t> dirty_slots;

        model_.processes().for_each([&](auto const& process, SlotId, ProcessId id) {
            using Process = std::remove_cvref_t<decltype(process)>;
            if constexpr (shell <= kmc::invalidation_hops<typename Model::Kinetics, Process>())
            {
                const bool eligible{ process.is_candidate(site) };
                is_candidate |= eligible;
                if constexpr (partial_invalidation and shell > 0 and
                    shell == kmc::invalidation_hops<typename Model::Kinetics, Process>() and
                    kmc::partial_invalidation<typename Model::Kinetics, Process>())
                {
                    static_assert(requires { process.neighbor_location(site, lattice::Index{}); },
                        "Partial invalidation requires ordered nearest-neighbor slots.");
                    // Source eligibility cannot change at this distance.
                    if (eligible)
                    {
                        if (not neighbors)
                            neighbors = microstate_.geometry().neighbors(index);
                        if (not dirty_slots)
                        {
                            dirty_slots = 0;
                            const auto count{ std::min<std::size_t>(64, neighbors->size()) };
                            for (SlotId slot{}; slot < count; ++slot)
                                if (updates_.site_queued[(*neighbors)[slot]])
                                    *dirty_slots |= std::uint64_t{ 1 } << slot;
                        }
                        total += update_process_slots<true>(process, id, site, index,
                            eligible, was_eligible, neighbors, *dirty_slots);
                    }
                }
                else
                    total += update_process_slots(process, id, site, index, eligible, was_eligible, neighbors);
            }
            else if (was_eligible)
            {
                // This entire process record remains valid. Source eligibility
                // is a separate predicate (even zero-rate sources can be eligible).
                if (not is_candidate)
                    is_candidate = process.is_candidate(site);
                total += slot_storage_.template get<Process>(index).rate(model_.kinetics().kinetic_classes());
            }
        });

        if (was_eligible or is_candidate)
            slot_storage_.cache_rate(index, total);
        source_eligible_[index] = is_candidate;
        return total;
    }

    template <class Model_>
    template <bool partial, class Process_, class Site_>
    Rate Simulation<Model_>::update_process_slots(
        Process_ const& process, ProcessId id, Site_ const& source, lattice::Index index,
        bool eligible, bool was_eligible, std::optional<lattice::NeighborRange>& neighbors,
        std::uint64_t dirty_slots)
    {
        if (not eligible and not was_eligible)
            return {};

        auto& current{ slot_storage_.template get<Process_>(index) };
        RateClassKey source_key{};

        if constexpr (partial)
        {
            if constexpr (Process_::slot_count < 64)
                dirty_slots &= (std::uint64_t{ 1 } << Process_::slot_count) - 1;
            while (dirty_slots)
            {
                const auto slot{ static_cast<SlotId>(std::countr_zero(dirty_slots)) };
                dirty_slots &= dirty_slots - 1;
                const auto key{classify_process_location(process, id, source,
                    process.neighbor_location(source, (*neighbors)[slot]), source_key)};
                const auto previous{ current.key(slot) };
                if (previous == key)
                    continue;
                if (class_counts_enabled_[id])
                {
                    if (previous != RateClassKey{})
                        update_class_count(previous, -1);
                    if (key != RateClassKey{})
                        update_class_count(key, 1);
                }
                if (key == RateClassKey{})
                    current.clear(slot);
                else
                    current.set(slot, static_cast<SlotKey>(key));
            }
            return current.rate(model_.kinetics().kinetic_classes());
        }

        std::remove_cvref_t<decltype(current)> next{};

        auto store = [&](SlotId slot, RateClassKey key) {
            next.set(slot, static_cast<SlotKey>(key));
        };

        SlotId slot{};
        if (eligible)
        {
            // Neighbor slots follow the order of the geometry stencil.
            if constexpr (requires { process.neighbor_location(source, lattice::Index{}); })
            {
                if (not neighbors)
                    neighbors = microstate_.geometry().neighbors(index);
                const auto count{ std::min<std::size_t>(Process_::slot_count, neighbors->size()) };
                for (; slot < count; ++slot)
                    store(slot, classify_process_location(process, id, source,
                        process.neighbor_location(source, (*neighbors)[slot]), source_key));
            }
            else
                for (; slot < Process_::slot_count; ++slot)
                    store(slot, kmc::has_slot(process, source, slot) ?
                        classify_process_location(process, id, source,
                            process.location(source, slot, microstate_), source_key) : RateClassKey{});
        }
        // Population differences include slots that cease to be eligible.
        if (class_counts_enabled_[id])
            current.population_changes(next, [this](RateClassKey key, std::ptrdiff_t change) {
                update_class_count(key, change);
            });

        const auto rate{ eligible ? next.rate(model_.kinetics().kinetic_classes()) : Rate{}};
        current = next;
        return rate;
    }

    template <class Model_>
    template <class Process_, class Site_>
    RateClassKey Simulation<Model_>::classify_process_location(
        Process_ const& process, ProcessId id, Site_ const& source,
        event::Location const& location, RateClassKey& source_key)
    {
        if (not kmc::is_location_candidate(process, location, microstate_))
            return {};

        auto& kinetics{ model_.kinetics() };
        // All eligible slots of a source-classified process share a key.
        if constexpr (Model::Kinetics::classification == Classification::source)
        {
            if (source_key == RateClassKey{})
                source_key = register_descriptor(id, kinetics.classify(process, source));
            return source_key;
        }
        else
            return register_descriptor(id, kinetics.classify(process, location, microstate_));
    }

    template <class Model_>
    void Simulation<Model_>::update_class_count(RateClassKey key, std::ptrdiff_t change)
    {
        assert(key != RateClassKey{} and change != 0);
        auto& count{ class_counts_[key] };
        auto& initial{ updates_.initial_counts[key] };
        if (not initial.has_value())
        {
            initial = count;
            updates_.classes.push_back(key);
        }
        if (change < 0)
        {
            assert(count >= static_cast<std::size_t>(-change));
            count -= static_cast<std::size_t>(-change);
        }
        else
            count += static_cast<std::size_t>(change);
    }

    template <class Model_>
    void Simulation<Model_>::finish_class_changes()
    {
        std::erase_if(updates_.classes, [this](RateClassKey key) {
            auto& initial{ updates_.initial_counts[key] };
            assert(initial.has_value());
            const bool unchanged{ *initial == class_counts_[key] };
            initial.reset();
            return unchanged;
        });
    }

    template <class Model_>
    void Simulation<Model_>::configure_class_counts(ClassCountSelection const& enabled)
    {
        if (class_counts_enabled_ == enabled)
            return;

        class_counts_enabled_ = enabled;
        class_counts_.assign(model_.kinetics().kinetic_classes().size(), 0);
        updates_.classes.clear();
        updates_.initial_counts.assign(class_counts_enabled() ? class_counts_.size() : 0, std::nullopt);
        if (not class_counts_enabled())
            return;

        for (lattice::Index index{}; index < source_eligible_.size(); ++index)
        {
            if (not source_eligible_[index])
                continue;
            model_.processes().for_each([&](auto const& process, SlotId, ProcessId id) {
                if (not enabled[id])
                    return;
                using Process = std::remove_cvref_t<decltype(process)>;
                auto const& record{ slot_storage_.template get<Process>(index) };
                for (SlotId slot{}; slot < Process::slot_count; ++slot)
                    if (auto const key{ record.key(slot) }; key != RateClassKey{})
                        ++class_counts_[key];
            });
        }
    }

    template <class Model_>
    Rate Simulation<Model_>::site_rate(lattice::Index index) const
    {
        if constexpr (not caches_site_rates)
            if (not source_eligible_[index])
                return {};
        return slot_storage_.rate(index, model_.kinetics().kinetic_classes());
    }

    template <class Model_>
    Rate Simulation<Model_>::block_rate(lattice::Index index) const
    {
        constexpr auto block_size{ std::size_t{ 1 } << rate_tree::base_level };

        const auto start{ index & ~(block_size - 1) };
        const auto count{ std::min(block_size, source_eligible_.size() - start) };
        Rate total{};
        for (std::size_t i{}; i < count; ++i)
            total += site_rate(start + i);
        return total;
    }

    template <class Model_>
    template <class Descriptor_>
    RateClassKey Simulation<Model_>::register_descriptor(
        ProcessId id, Descriptor_ const& descriptor)
    {
        auto& kinetics{ model_.kinetics() };
        const auto key{ kinetics.key(descriptor) };
        if constexpr (fixed_catalogue)
            return kinetics.register_fixed_class(key, id, [&] {
                return kinetics.rate(descriptor);
            });
        else
        {
            if constexpr (std::numeric_limits<SlotKey>::max() < std::numeric_limits<RateClassKey>::max())
                if (key > std::numeric_limits<SlotKey>::max())
                    throw std::overflow_error{"Kinetic class key exceeds SlotKey capacity."};

            const auto registered{kinetics.register_class(key, id, [&] {
                return kinetics.rate(descriptor);
            })};

            if (class_counts_.size() < kinetics.kinetic_classes().size())
            {
                class_counts_.resize(kinetics.kinetic_classes().size());
                if (class_counts_enabled())
                    updates_.initial_counts.resize(class_counts_.size());
            }

            return registered;
        }
    }

    template <class Model_>
    void Simulation<Model_>::update_all_rates()
    {
        auto& kinetics{ model_.kinetics() };
        kinetics.refresh_rates();
        kinetics.refresh_classes([&](RateClassKey key) {
            return kinetics.rate(kinetics.descriptor(key));
        });

        for (lattice::Index index{}; index < source_eligible_.size(); ++index)
        {
            update_site_classes(index);
            updates_.site_queued[index] = false;
        }
        std::fill(updates_.block_queued.begin(), updates_.block_queued.end(), false);

        constexpr auto block_size{ std::size_t{ 1 } << rate_tree::base_level };
        for (std::size_t index{}; index < source_eligible_.size(); index += block_size)
        {
            const auto block_index{ index };
            rate_tree_->update_rate(block_index, block_rate(block_index));
        }
    }
}

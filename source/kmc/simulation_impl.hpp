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
    template <class Model_, simulation::Policy policy_>
    Simulation<Model_, policy_>::Simulation(Setup const& setup, lattice::SharedGeometry geometry)
        : simulation::Base{ setup.seed },
          microstate_{ setup.create_microstate(rng_, std::move(geometry)) },
          model_{ setup.model }
    {
        const auto site_count{ microstate_.geometry().size() };
        rate_tree_ = rate_tree::make_entry(site_count);
        source_eligible_.resize(site_count);
        affected_sites_.resize(site_count);
        affected_blocks_.resize(site_count);
        slot_storage_.resize(site_count);
        model_.kinetics().resize_classes(model_.kinetics().number_keys());
        populations_.resize(model_.kinetics().kinetic_classes().size());

        update_all_rates();
    }

    template <class Model_, simulation::Policy policy_>
    bool Simulation<Model_, policy_>::iterate(std::span<EventObserver* const> accepted,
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
        const auto source{ microstate_.geometry().neighbors(selection.source) };
        model_.processes().visit(selection.slot, [&](auto const& process, SlotId slot, ProcessId id) {
            const auto record{ kmc::make_record(process, slot, id, source, microstate_, selection.class_key) };
            if (record.outcome == event::Outcome::accepted)
            {
                for (auto* observer : accepted)
                    observer->observe_selected(record);
                record_attempt(true);

                execute_event(process, record, source);

                for (auto* observer : processed)
                    observer->observe_processed(record);
            }
            else if (record.outcome == event::Outcome::rejected)
            {
                for (auto* observer : rejected)
                    observer->observe_selected(record);
                record_attempt(false);
            }
        });

        return true;
    }

    template <class Model_, simulation::Policy policy_>
    template <class Process_>
    void Simulation<Model_, policy_>::execute_event(Process_ const& process, event::Record const& record,
        lattice::Neighborhood const& source)
    {
        // The source is already resolved; acquire remaining accepted endpoints.
        std::array<lattice::Neighborhood, event::Location::capacity> neighborhoods{ source };
        const auto sites{ record.sites() };
        for (std::size_t endpoint{ 1 }; endpoint < sites.size(); ++endpoint)
            neighborhoods[endpoint] = microstate_.geometry().neighbors(sites[endpoint]);
        const auto resolved{ std::span{ neighborhoods }.first(sites.size()) };
        process.execute(resolved, microstate_);
        update_affected_rates(resolved);
    }

    template <class Model_, simulation::Policy policy_>
    typename Simulation<Model_, policy_>::Selection
    Simulation<Model_, policy_>::select_event_slot(Rate total_rate)
    {
        Rate selected_rate{ total_rate * rng_.fraction() };
        // iterate() has validated the positive total; the RNG supplies a fraction in [0, 1).
        const auto block{ rate_tree_->index_unchecked(selected_rate, total_rate) };
        constexpr auto block_size{ std::size_t{ 1 } << rate_tree::base_level };
        assert(block < source_eligible_.size());
        const auto count{ std::min(block_size, source_eligible_.size() - block) };
        const auto site_index{ block + rate_tree::select_interval(
            selected_rate, count, [&](std::size_t i) { return site_rate(block + i); }) };

        const auto selected{slot_storage_.select(site_index, selected_rate,
            model_.kinetics().kinetic_classes())};
        return { site_index, selected.slot, selected.key };
    }

    template <class Model_, simulation::Policy policy_>
    void Simulation<Model_, policy_>::update_affected_rates(
        std::span<lattice::Neighborhood const> sites)
    {
        populations_.begin_event();
        affected_sites_.clear();
        affected_blocks_.clear();
        update_affected_sites(sites);
        affected_blocks_.apply(*rate_tree_, [this](auto index) { return block_rate(index); });
        populations_.finish_event();
    }

    template <class Model_, simulation::Policy policy_>
    void Simulation<Model_, policy_>::update_affected_sites(
        std::span<lattice::Neighborhood const> sites)
    {
        auto update_site = [&]<std::size_t shell>(lattice::Index site,
            lattice::Neighborhood const* resolved) {
            std::optional<lattice::Neighborhood> neighbors;
            if (resolved)
                neighbors = *resolved;
            update_site_rate<shell>(site, neighbors);
        };

        affected_sites_.template visit<Model::invalidation_hops, Model::uniform_invalidation,
            partial_invalidation>(sites, microstate_.geometry(), update_site);
    }

    template <class Model_, simulation::Policy policy_>
    template <std::size_t shell>
    void Simulation<Model_, policy_>::update_site_rate(lattice::Index index,
        std::optional<lattice::Neighborhood>& neighbors)
    {
        if constexpr (caches_site_rates)
        {
            const auto old_rate{ site_rate(index) };
            const auto new_rate{ update_site_classes<shell>(index, neighbors) };
            if (new_rate != old_rate)
                affected_blocks_.add(index);
        }
        else
        {
            if (update_site_classes<shell>(index, neighbors))
                affected_blocks_.add(index);
        }
        if constexpr (not partial_invalidation)
            affected_sites_.release(index);
    }

    template <class Model_, simulation::Policy policy_>
    template <std::size_t shell>
    auto Simulation<Model_, policy_>::update_site_classes(lattice::Index index,
        std::optional<lattice::Neighborhood>& neighbors) -> UpdateResult
    {
        const auto site{ microstate_.site(index) };
        const bool was_eligible{ source_eligible_[index] };
        bool is_candidate{};
        UpdateResult result{};
        auto accumulate = [&](UpdateResult update) {
            if constexpr (caches_site_rates)
                result += update;
            else
                result |= update;
        };
        std::optional<std::uint64_t> dirty_slots;

        model_.processes().for_each([&](auto const& process, SlotId, ProcessId id) {
            using Process = std::remove_cvref_t<decltype(process)>;
            constexpr auto hops{ kmc::invalidation_hops<typename Model::Kinetics, Process>() };

            if constexpr (shell <= hops)
            {
                const bool eligible{ process.is_candidate(site) };
                is_candidate |= eligible;
                if constexpr (partial_invalidation and shell > 0 and
                    shell == hops and
                    kmc::partial_invalidation<typename Model::Kinetics, Process>())
                {
                    static_assert(Process::slot_layout == SlotLayout::neighbor,
                        "Partial invalidation requires ordered nearest-neighbor slots.");
                    // Source eligibility cannot change at this distance.
                    if (not eligible)
                        return;

                    if (not neighbors)
                        neighbors = microstate_.geometry().neighbors(index);
                    if (not dirty_slots)
                        dirty_slots = affected_sites_.dirty_slots(*neighbors);

                    accumulate(update_slots(process, id, site, *neighbors, *dirty_slots));
                }
                else
                    accumulate(rebuild_slots(process, id, site, index, eligible, was_eligible, neighbors));
            }
            else if (was_eligible)
            {
                // This entire process record remains valid. Source eligibility
                // is a separate predicate (even zero-rate sources can be eligible).
                if (not is_candidate)
                    is_candidate = process.is_candidate(site);
                if constexpr (caches_site_rates)
                    result += slot_storage_.template get<Process>(index).rate(model_.kinetics().kinetic_classes());
            }
        });

        if constexpr (caches_site_rates)
        {
            if (was_eligible or is_candidate)
                slot_storage_.cache_rate(index, result);
        }
        else
            result |= was_eligible != is_candidate;
        source_eligible_[index] = is_candidate;
        return result;
    }

    template <class Model_, simulation::Policy policy_>
    template <class Process_, class Site_>
    auto Simulation<Model_, policy_>::update_slots(Process_ const& process, ProcessId id,
        Site_ const& source, lattice::Neighborhood const& neighbors,
        std::uint64_t dirty_slots) -> UpdateResult
    {
        auto& current{ slot_storage_.template get<Process_>(neighbors.index()) };
        RateClassKey source_key{};
        [[maybe_unused]] bool changed{};

        if constexpr (Process_::slot_count < 64)
            dirty_slots &= (std::uint64_t{ 1 } << Process_::slot_count) - 1;

        while (dirty_slots)
        {
            const auto slot{ static_cast<SlotId>(std::countr_zero(dirty_slots)) };
            dirty_slots &= dirty_slots - 1;
            const auto key{ kmc::is_slot_candidate(process, source, slot) ? classify(process, id, source,
                slot_location<Process_>(neighbors, slot), source_key) : RateClassKey{} };
            const auto previous{ current.key(slot) };
            if (previous == key)
                continue;
            if constexpr (not caches_site_rates)
                changed = true;

            if (populations_.enabled(id))
            {
                if (previous != RateClassKey{})
                    populations_.update(previous, -1);
                if (key != RateClassKey{})
                    populations_.update(key, 1);
            }

            if (key == RateClassKey{})
                current.clear(slot);
            else
                current.set(slot, static_cast<SlotKey>(key));
        }

        if constexpr (caches_site_rates)
            return current.rate(model_.kinetics().kinetic_classes());
        else
            return changed;
    }

    template <class Model_, simulation::Policy policy_>
    template <class Process_, class Site_>
    auto Simulation<Model_, policy_>::rebuild_slots(Process_ const& process, ProcessId id,
        Site_ const& source, lattice::Index index, bool eligible, bool was_eligible,
        std::optional<lattice::Neighborhood>& neighbors) -> UpdateResult
    {
        if (not eligible and not was_eligible)
            return {};

        auto& current{ slot_storage_.template get<Process_>(index) };
        using Record = std::remove_cvref_t<decltype(current)>;
        RateClassKey source_key{};
        Record next{};
        UpdateResult result{};

        auto store = [&](SlotId slot, RateClassKey key) {
            next.set(slot, static_cast<SlotKey>(key));
            if constexpr (caches_site_rates and not Record::shares_class)
                if (key != RateClassKey{})
                    result += model_.kinetics().kinetic_classes()[key].rate;
        };

        if (eligible)
        {
            // Neighbor slots follow the order of the geometry stencil.
            if constexpr (Process_::slot_layout == SlotLayout::neighbor)
            {
                if (not neighbors)
                    neighbors = microstate_.geometry().neighbors(index);
                const auto count{ std::min<std::size_t>(Process_::slot_count, neighbors->size()) };
                for (SlotId slot{}; slot < count; ++slot)
                    store(slot, kmc::is_slot_candidate(process, source, slot) ?
                        classify(process, id, source,
                            slot_location<Process_>(*neighbors, slot), source_key) : RateClassKey{});
            }
            else
                for (SlotId slot{}; slot < Process_::slot_count; ++slot)
                    store(slot, kmc::is_slot_candidate(process, source, slot) ?
                        classify(process, id, source,
                            slot_location<Process_>(index, slot), source_key) : RateClassKey{});
        }
        // Population differences include slots that cease to be eligible.
        if (populations_.enabled(id))
            current.population_changes(next, [this](RateClassKey key, std::ptrdiff_t change) {
                populations_.update(key, change);
            });

        if constexpr (caches_site_rates)
        {
            // Shared records retain their class-rate times population reduction.
            if constexpr (Record::shares_class)
                if (eligible)
                    result = next.rate(model_.kinetics().kinetic_classes());
        }
        else
            result = current != next;
        current = next;
        return result;
    }

    template <class Model_, simulation::Policy policy_>
    template <class Process_, class Site_>
    RateClassKey Simulation<Model_, policy_>::classify(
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
                source_key = register_class(id, kinetics.classify(process, source));
            return source_key;
        }
        else
            return register_class(id, kinetics.classify(process, location, microstate_));
    }

    template <class Model_, simulation::Policy policy_>
    void Simulation<Model_, policy_>::configure_class_counts(ClassCountSelection const& enabled)
    {
        if (not populations_.configure(enabled) or not populations_.enabled())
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
                        populations_.count(key);
            });
        }
    }

    template <class Model_, simulation::Policy policy_>
    Rate Simulation<Model_, policy_>::site_rate(lattice::Index index) const
    {
        if constexpr (not caches_site_rates)
            if (not source_eligible_[index])
                return {};
        return slot_storage_.rate(index, model_.kinetics().kinetic_classes());
    }

    template <class Model_, simulation::Policy policy_>
    Rate Simulation<Model_, policy_>::block_rate(lattice::Index index) const
    {
        constexpr auto block_size{ std::size_t{ 1 } << rate_tree::base_level };

        const auto start{ index & ~(block_size - 1) };
        const auto count{ std::min(block_size, source_eligible_.size() - start) };
        Rate total{};
        for (std::size_t i{}; i < count; ++i)
            total += site_rate(start + i);
        return total;
    }

    template <class Model_, simulation::Policy policy_>
    template <class Descriptor_>
    RateClassKey Simulation<Model_, policy_>::register_class(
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

            if (populations_.counts().size() < kinetics.kinetic_classes().size())
                populations_.resize(kinetics.kinetic_classes().size());

            return registered;
        }
    }

    template <class Model_, simulation::Policy policy_>
    void Simulation<Model_, policy_>::update_all_rates()
    {
        auto& kinetics{ model_.kinetics() };
        kinetics.refresh_rates();
        kinetics.refresh_classes([&](RateClassKey key) {
            return kinetics.rate(kinetics.descriptor(key));
        });

        for (lattice::Index index{}; index < source_eligible_.size(); ++index)
        {
            std::optional<lattice::Neighborhood> neighbors;
            update_site_classes(index, neighbors);
            affected_sites_.release(index);
        }
        affected_blocks_.reset();

        constexpr auto block_size{ std::size_t{ 1 } << rate_tree::base_level };
        for (std::size_t index{}; index < source_eligible_.size(); index += block_size)
        {
            const auto block_index{ index };
            rate_tree_->update_rate(block_index, block_rate(block_index));
        }
    }
}

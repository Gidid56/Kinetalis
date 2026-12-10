#pragma once
#include <algorithm>
#include <cassert>
#include <cstddef>
#include <functional>
#include <ranges>
#include <span>
#include <stdexcept>
#include <stop_token>
#include "analysis_plan.h"
#include "utility/utility.h"

#include <cmath>

namespace kmc
{
    template <class ModelT>
    RejectionTreeSimulation<ModelT>::RejectionTreeSimulation(Setup<ModelT> const& setup, lattice::GeometryCache* cache)
        : Simulation{ setup.seed },
          microstate_{ setup.create_microstate(rng_, cache) },
          model_{ setup.model }
    {
        const auto site_count{ microstate_.geometry().sites().size() };
        constexpr auto block_size{ std::size_t{ 1 } << rate_tree::baseLevel };
        rate_tree_ = rate_tree::make_entry(site_count);
        site_rates_.resize(site_count);
        site_flags_.resize(site_count);
        block_update_queued_.resize((site_count + block_size - 1) / block_size);
        slot_storage_.resize(site_count);
        model_.kinetics().resize_classes(model_.kinetics().number_keys());
        class_counts_.resize(model_.kinetics().kinetic_classes().size());

        update_all_rates();
    }

    template <class ModelT>
    simulation::Status
    RejectionTreeSimulation<ModelT>::run(AnalysisPlan<ModelT>& analysis_plan, std::stop_token token)
    {
        analysis_plan.validate_session(*this);
        analysis_plan.refresh_subscriptions();
        configure_class_counts(analysis_plan.requires_class_counts());

        analysis_plan.observe_started(*this);

        status_ = simulation::Status::running;
        utility::Guard guard{ timer_ };

        while (not analysis_plan.stop_requested(*this))
        {
            if (token.stop_requested())
            {
                timer_.stop();
                analysis_plan.observe_paused(*this);
                return status_ = simulation::Status::paused;
            }

            const auto total_rate{ rate_tree_->rate_sum() };
            total_rate.validate();
            if (total_rate == Rate{})
            {
                timer_.stop();
                analysis_plan.observe_completed(*this);
                return status_ = simulation::Status::exhausted;
            }

            const auto escape_time{ 1u / total_rate };
            const auto increment{ -physics::log1p(-rng_.probability()) * escape_time };
            time_ += increment;

            auto const selection{ select_event_slot(total_rate) };
            auto record{ model_.processes().make_record(
                selection.slot,
                selection.source,
                microstate_,
                selection.class_key) };

            analysis_plan.observe_selected(record);

            if (record.outcome == event::Outcome::accepted)
            {
                ++step_;

                model_.processes().execute(selection.slot, record.location(), microstate_);

                update_affected_rates(record);

                analysis_plan.observe_processed(record);
            }
            else if (record.outcome == event::Outcome::rejected)
            {
                ++rejections_;
            }

            analysis_plan.observe_step(*this, step_);
        }

        timer_.stop();
        analysis_plan.observe_completed(*this);
        return status_ = simulation::Status::analysed;
    }

    template <class ModelT>
    typename RejectionTreeSimulation<ModelT>::Selection
    RejectionTreeSimulation<ModelT>::select_event_slot(Rate total_rate)
    {
        Rate selected_rate{ total_rate * rng_.probability() };
        const auto block{ rate_tree_->index(selected_rate) };
        constexpr auto block_size{ std::size_t{1} << rate_tree::baseLevel };
        if (block >= site_rates_.size())
            throw std::logic_error{ "Selected block is outside the microstate." };
        const auto count{ std::min(block_size, site_rates_.size() - block) };
        const auto site_index{ static_cast<lattice::Index>(block + rate_tree::select_interval(
            selected_rate, count, [&](std::size_t i) { return site_rates_[block + i]; })) };

        const auto slot{ rate_tree::select_interval(selected_rate, ModelT::slots_per_site,
            [&](std::size_t i) {
                return model_.kinetics().kinetic_classes()[slot_storage_.key(site_index, i)].rate;
            }) };
        return { site_index, slot, slot_storage_.key(site_index, slot) };
    }

    template <class ModelT>
    void RejectionTreeSimulation<ModelT>::update_affected_rates(event::Record const& record)
    {
        affected_sites_.clear();
        block_updates_.clear();
        changed_class_keys_.clear();

        for (auto site : record.sites())
            collect_affected_sites<ModelT::KineticsType::invalidation_hops>(site);

        for (auto site : affected_sites_)
            update_site_rate(site);

        std::ranges::sort(block_updates_, {}, &rate_tree::BlockUpdate::index);
        for (auto& update : block_updates_)
        {
            update.rate = block_rate(update.index);
            block_update_queued_[update.index >> rate_tree::baseLevel] = false;
        }
        rate_tree_->update_rates(block_updates_);
    }

    template <class ModelT>
    template <std::size_t RemainingHops>
    void RejectionTreeSimulation<ModelT>::collect_affected_sites(lattice::Index index)
    {
        if constexpr (RemainingHops > 0)
            for (auto neighbor : microstate_.geometry().neighbors(index))
                collect_affected_sites<RemainingHops - 1>(neighbor);

        auto& flags{ site_flags_[index] };
        if (flags.update_queued)
            return;

        if (not flags.source_eligible and
            not model_.processes().is_candidate(microstate_.site(index)))
            return;

        flags.update_queued = true;
        affected_sites_.push_back(index);
    }

    template <class ModelT>
    void RejectionTreeSimulation<ModelT>::update_site_rate(lattice::Index index)
    {
        auto& flags{ site_flags_[index] };
        auto& old_rate{ site_rates_[index] };
        Rate new_rate{ update_site_classes(index) };

        if (new_rate != old_rate)
        {
            old_rate = new_rate;

            constexpr lattice::Index block_mask{ (lattice::Index{ 1 } << rate_tree::baseLevel) - 1 };
            auto const block_start{ index & ~block_mask };
            auto const block{ block_start >> rate_tree::baseLevel };

            if (not block_update_queued_[block])
            {
                block_update_queued_[block] = true;
                block_updates_.push_back({ block_start, {} });
            }
        }
        flags.update_queued = false;
    }

    template <class ModelT>
    Rate RejectionTreeSimulation<ModelT>::update_site_classes(lattice::Index index)
    {
        auto const site{ microstate_.site(index) };

        Rate total_rate{};
        bool is_candidate{};

        model_.processes().for_each([&](auto const& process, SlotId offset, ProcessId id) {
            const bool eligible{ process.is_candidate(site) };
            is_candidate |= eligible;
            total_rate += update_process_slots(process, id, site, index, offset, eligible);
        });

        site_flags_[index].source_eligible = is_candidate;
        return total_rate;
    }

    template <class ModelT>
    template <class P, class Site>
    Rate RejectionTreeSimulation<ModelT>::update_process_slots(
        P const& process, ProcessId id, Site const& source, lattice::Index index, std::size_t first, bool eligible)
    {
        if (not eligible and not site_flags_[index].source_eligible)
            return {};

        using Storage = SlotStorage<ModelT>;
        constexpr bool compressed{ Storage::template compressed<P> };
        [[maybe_unused]] std::array<SlotKey, Storage::mask_words(P::slot_count)> masks{};
        Rate total_rate{};
        RateClassKey source_key{};
        for (SlotId slot{}; slot < P::slot_count; ++slot)
        {
            const auto key{ eligible ?
                classify_process_slot(process, id, source, slot, source_key) : RateClassKey{} };

            if constexpr (compressed)
            {
                if (class_counts_enabled_)
                    update_class_count(slot_storage_.key(index, first + slot), key);
                if (key != RateClassKey{})
                    masks[slot / Storage::word_bits] |= Storage::mask_bit(slot);
            }
            else
            {
                const auto old_key{ slot_storage_.key(index, first + slot) };
                if (old_key != key)
                {
                    update_class_count(old_key, key);
                    slot_storage_.set_independent(index, first + slot, key);
                }
            }

            // Preserve the original per-slot floating-point summation order.
            if (key != RateClassKey{})
                total_rate += model_.kinetics().kinetic_classes()[key].rate;
        }

        if constexpr (compressed)
            slot_storage_.template set_shared<P>(index, first, source_key, masks);

        return total_rate;
    }

    template <class ModelT>
    template <class P, class Site>
    RateClassKey RejectionTreeSimulation<ModelT>::classify_process_slot(
        P const& process, ProcessId id, Site const& source, SlotId slot, RateClassKey& source_key)
    {
        if (not kmc::has_slot(process, source, slot))
            return {};

        auto location{ process.location(source, slot, microstate_) };

        if (not kmc::is_location_candidate(process, location, microstate_))
            return {};

        auto& kinetics{ model_.kinetics() };
        // Explicit opt-in: all valid slots of this process at this source share
        // a descriptor. Still evaluate every slot's candidate predicate.
        if constexpr (IsSourceClassified<typename ModelT::KineticsType, P, MicrostateType, Site>)
        {
            if (source_key == RateClassKey{})
                source_key = register_descriptor(id, kinetics.classify_source(process, source));
            return source_key;
        }
        else
            return register_descriptor(id, kinetics.classify(process, location, microstate_));
    }

    template <class ModelT>
    void RejectionTreeSimulation<ModelT>::update_class_count(RateClassKey old_key, RateClassKey new_key)
    {
        if (old_key == new_key)
            return;

        if (class_counts_enabled_)
        {
            if (old_key != RateClassKey{})
            {
                --class_counts_[old_key];
                changed_class_keys_.push_back(old_key);
            }
            if (new_key != RateClassKey{})
            {
                ++class_counts_[new_key];
                changed_class_keys_.push_back(new_key);
            }
        }

    }

    template <class ModelT>
    void RejectionTreeSimulation<ModelT>::configure_class_counts(bool enabled)
    {
        if (class_counts_enabled_ == enabled)
            return;

        class_counts_.assign(model_.kinetics().kinetic_classes().size(), 0);
        if (enabled)
            for (lattice::Index index{}; index < site_rates_.size(); ++index)
                for (SlotId slot{}; slot < ModelT::slots_per_site; ++slot)
                    if (auto const key{ slot_storage_.key(index, slot) }; key != RateClassKey{})
                        ++class_counts_[key];
        class_counts_enabled_ = enabled;
    }

    template <class ModelT>
    Rate RejectionTreeSimulation<ModelT>::block_rate(lattice::Index index)
    {
        constexpr auto block_size{ std::size_t{ 1 } << rate_tree::baseLevel };

        const auto start{ index & ~(block_size - 1) };
        const auto count{ std::min(block_size, site_rates_.size() - start) };
        const auto rates{ std::span{ site_rates_ }.subspan(start, count) };

        return std::ranges::fold_left(rates, Rate{}, std::plus{});
    }

    template <class ModelT>
    template <class Descriptor>
    RateClassKey RejectionTreeSimulation<ModelT>::register_descriptor(
        ProcessId id, Descriptor const& descriptor)
    {
        auto& kinetics{ model_.kinetics() };
        const auto key{ kinetics.key(descriptor) };
        if constexpr (std::numeric_limits<SlotKey>::max() < std::numeric_limits<RateClassKey>::max())
            if (key > std::numeric_limits<SlotKey>::max())
                throw std::overflow_error{ "Kinetic class key exceeds SlotKey capacity." };

        const auto registered{ kinetics.register_class(key, id, [&] {
            return kinetics.rate(descriptor);
        }) };

        if (class_counts_.size() < kinetics.kinetic_classes().size())
            class_counts_.resize(kinetics.kinetic_classes().size());

        return registered;
    }

    template <class ModelT>
    void RejectionTreeSimulation<ModelT>::update_all_rates()
    {
        auto& kinetics{ model_.kinetics() };
        kinetics.refresh_rates();
        kinetics.refresh_classes([&](RateClassKey key) {
            return kinetics.rate(kinetics.descriptor(key));
        });

        for (lattice::Index index{}; index < site_rates_.size(); ++index)
        {
            site_rates_[index] = update_site_classes(index);
            site_flags_[index].update_queued = false;
        }
        std::fill(block_update_queued_.begin(), block_update_queued_.end(), false);

        constexpr auto block_size{ std::size_t{ 1 } << rate_tree::baseLevel };
        for (std::size_t index{}; index < site_rates_.size(); index += block_size)
        {
            const auto block_index{ static_cast<rate_tree::Index>(index) };
            rate_tree_->update_rate(block_index, block_rate(block_index));
        }
    }
}

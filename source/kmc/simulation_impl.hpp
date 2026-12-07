#pragma once
#include "analysis_plan.h"
#include "lattice/lattice.h"
#include "utility/utility.h"

#include <cmath>

namespace kmc
{
    template <class ModelT>
    RejectionTreeSimulation<ModelT>::RejectionTreeSimulation(Setup<ModelT> const& setup)
        : Simulation{ setup.make_lattice, setup.seed },
          model_{ setup.model }
    {
        rate_tree_ = rate_tree::make_entry(lattice_.sites().size());
        site_rates_.resize(lattice_.sites().size());
        slot_class_keys_.resize(lattice_.sites().size() * ModelT::slots_per_site);
        model_.kinetics().resize_classes(model_.kinetics().number_keys());
        class_counts_.resize(model_.kinetics().kinetic_classes().size());

        update_all_rates();
    }

    template <class ModelT>
    simulation::Status
    RejectionTreeSimulation<ModelT>::run(AnalysisPlan& analysis_plan, std::stop_token token)
    {
        utility::Guard guard{ timer_ };

        analysis_plan.refresh_subscriptions();
        configure_class_counts(analysis_plan.requires_class_counts());

        if (status_ == simulation::Status::created)
            analysis_plan.observe_started(*this);

        status_ = simulation::Status::running;

        while (not analysis_plan.stop_requested(*this))
        {
            if (token.stop_requested())
                return status_ = simulation::Status::paused;

            const auto total_rate{ rate_tree_->rate_sum() };
            physics::validate_value<physics::Domain::non_negative,
                physics::NumericalRange::finite, std::domain_error>(
                total_rate.value(), "Total kinetic rate must be finite and non-negative.");
            if (total_rate == Rate{})
            {
                analysis_plan.observe_completed(*this);
                return status_ = simulation::Status::exhausted;
            }

            const auto escape_time{ (1_ratio / total_rate).template to<physics::quantity::Duration>() };
            const auto increment{ -std::log1p(-rng_.probability().value()) * escape_time.value() };
            time_ += physics::quantity::Duration{ increment };

            auto const selection{ select_event_slot(total_rate) };
            auto record{ model_.processes().make_record(
                selection.slot,
                lattice_.sites()[selection.source],
                lattice_,
                selection.class_key) };

            analysis_plan.observe_selected(record);

            if (record.outcome == event::Outcome::accepted)
            {
                ++step_;

                model_.processes().execute(selection.slot, record.location(), lattice_);

                update_affected_rates(record);

                analysis_plan.observe_processed(record);
            }
            else if (record.outcome == event::Outcome::rejected)
            {
                ++rejections_;
            }

            analysis_plan.observe_step(*this, step_);
        }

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
            throw std::logic_error{ "Selected block is outside the lattice." };
        const auto count{ std::min(block_size, site_rates_.size() - block) };
        const auto site_index{ static_cast<lattice::Index>(block + rate_tree::select_interval(
            selected_rate, count, [&](std::size_t i) { return site_rates_[block + i]; })) };

        const auto first{ static_cast<std::size_t>(site_index) * ModelT::slots_per_site };
        const auto slot{ rate_tree::select_interval(selected_rate, ModelT::slots_per_site,
            [&](std::size_t i) {
                return model_.kinetics().kinetic_classes()[slot_class_keys_[first + i]].rate;
            }) };
        return { site_index, slot, slot_class_keys_[first + slot] };
    }

    template <class ModelT>
    void RejectionTreeSimulation<ModelT>::update_affected_rates(event::Record const& record)
    {
        affected_sites_.clear();
        block_updates_.clear();
        changed_class_keys_.clear();

        for (auto* site : record.sites())
            collect_affected_sites<ModelT::KineticsType::invalidation_hops>(*site);

        for (auto* site : affected_sites_)
            update_site_rate(*site);

        std::ranges::sort(block_updates_, {}, &rate_tree::BlockUpdate::index);
        for (auto& update : block_updates_)
        {
            auto& block_site{ lattice_.sites()[update.index] };
            update.rate = block_rate(block_site);
            block_site.set_block_update_queued(false);
        }
        rate_tree_->update_rates(block_updates_);
    }

    template <class ModelT>
    template <std::size_t RemainingHops>
    void RejectionTreeSimulation<ModelT>::collect_affected_sites(lattice::Site& site)
    {
        if constexpr (RemainingHops > 0)
            for (auto* neighbor : lattice_.neighbors(site))
                collect_affected_sites<RemainingHops - 1>(*neighbor);

        if (site.is_site_update_queued())
            return;

        if (not site.is_source_eligible() and not model_.processes().is_candidate(site))
            return;

        site.set_site_update_queued(true);
        affected_sites_.push_back(&site);
    }

    template <class ModelT>
    void RejectionTreeSimulation<ModelT>::update_site_rate(lattice::Site& site)
    {
        if (not site.is_site_update_queued())
            return;

        auto& old_rate{ site_rates_[site.index()] };

        Rate new_rate{ update_site_classes(site) };

        if (new_rate != old_rate)
        {
            old_rate = new_rate;

            constexpr lattice::Index block_mask{ (lattice::Index{ 1 } << rate_tree::baseLevel) -
                                                 1 };
            auto const block_start{ site.index() & ~block_mask };

            auto& block_site{ lattice_.sites()[block_start] };
            if (not block_site.is_block_update_queued())
            {
                block_site.set_block_update_queued(true);
                block_updates_.push_back({ block_start, {} });
            }
        }
        site.set_site_update_queued(false);
    }

    template <class ModelT>
    Rate RejectionTreeSimulation<ModelT>::update_site_classes(lattice::Site& site)
    {
        const auto first{ static_cast<std::size_t>(site.index()) * ModelT::slots_per_site };

        Rate total_rate{};
        bool is_candidate{};

        model_.processes().for_each([&](auto const& process, std::size_t offset) {
            const bool eligible{ process.is_candidate(site) };
            is_candidate |= eligible;
            total_rate += update_process_slots(process, site, first + offset, eligible);
        });

        site.set_source_eligible(is_candidate);
        return total_rate;
    }

    template <class ModelT>
    template <Process P>
    Rate RejectionTreeSimulation<ModelT>::update_process_slots(
        P const& process,
        lattice::Site& site,
        std::size_t first,
        bool eligible)
    {
        if (not eligible)
        {
            if (site.is_source_eligible())
                for (SlotId slot{}; slot < P::slot_count; ++slot)
                    set_class_key(first + slot, RateClassKey{});
            return {};
        }

        Rate total_rate{};
        for (SlotId slot{}; slot < P::slot_count; ++slot)
        {
            const auto key{ classify_process_slot(process, site, slot) };
            set_class_key(first + slot, key);

            if (key != RateClassKey{})
                total_rate += model_.kinetics().kinetic_classes()[key].rate;
        }
        return total_rate;
    }

    template <class ModelT>
    template <Process P>
    RateClassKey RejectionTreeSimulation<ModelT>::classify_process_slot(
        P const& process,
        lattice::Site& site,
        SlotId slot)
    {
        if (not kmc::has_slot(process, site, slot))
            return {};

        auto location{ kmc::make_location(process, site, slot, lattice_) };
        assert(location.sites().size() == P::cluster_size);

        if (not kmc::is_location_candidate(process, location))
            return {};

        return register_class(P::event, location);
    }

    template <class ModelT>
    void RejectionTreeSimulation<ModelT>::set_class_key(std::size_t index, RateClassKey new_key)
    {
        auto& old_key{ slot_class_keys_[index] };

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

        old_key = new_key;
    }

    template <class ModelT>
    void RejectionTreeSimulation<ModelT>::configure_class_counts(bool enabled)
    {
        if (class_counts_enabled_ == enabled)
            return;

        class_counts_.assign(model_.kinetics().kinetic_classes().size(), 0);
        if (enabled)
            for (auto const key : slot_class_keys_)
                if (key != RateClassKey{})
                    ++class_counts_[key];
        class_counts_enabled_ = enabled;
    }

    template <class ModelT>
    Rate RejectionTreeSimulation<ModelT>::block_rate(lattice::Site& site)
    {
        constexpr auto block_size{ std::size_t{ 1 } << rate_tree::baseLevel };

        const auto start{ site.index() & ~(block_size - 1) };
        const auto count{ std::min(block_size, site_rates_.size() - start) };
        const auto rates{ std::span{ site_rates_ }.subspan(start, count) };

        return std::ranges::fold_left(rates, Rate{}, std::plus{});
    }

    template <class ModelT>
    RateClassKey RejectionTreeSimulation<ModelT>::register_class(
        event::Type type,
        event::Location const& location)
    {
        auto& kinetics{ model_.kinetics() };
        const auto descriptor{ kinetics.classify(type, location, lattice_) };
        const auto key{ kinetics.key(descriptor) };
        const auto registered{ kinetics.register_class(key, type, [&] {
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

        for (auto& site : lattice_.sites())
        {
            site_rates_[site.index()] = update_site_classes(site);
            site.set_site_update_queued(false);
            site.set_block_update_queued(false);
        }

        constexpr auto block_size{ std::size_t{ 1 } << rate_tree::baseLevel };
        for (lattice::Index index{}; index < site_rates_.size(); index += block_size)
            rate_tree_->update_rate(index, block_rate(lattice_.sites()[index]));
    }
}

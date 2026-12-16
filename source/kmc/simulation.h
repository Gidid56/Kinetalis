#pragma once
#include <algorithm>
#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <concepts>
#include <limits>
#include <type_traits>
#include <memory>
#include <optional>
#include <string>
#include <span>
#include <utility>
#include <vector>
#include "simulation/base.h"
#include "model.h"
#include "event.h"
#include "rate_tree.h"
#include "simulation/setup.h"
#include "slot_storage.h"
#include "class_populations.h"
#include "affected_sites.h"
#include "observer.h"
#include "simulation/analysis_plan.h"

#include <stop_token>

template <class Model_, simulation::Policy policy_>
class kmc::Simulation final : public simulation::Base
{
public:
    static constexpr auto algorithm{ simulation::Algorithm::kmc };
    static constexpr auto policy{ policy_ };
    static constexpr std::string_view algorithm_name{"KMC"};
    using Model = Model_;
    using EventObserver = kmc::EventObserver;
    using Setup = simulation::Setup<Model>;
    using AnalysisPlan = simulation::AnalysisPlan<Simulation>;
    using Microstate = typename Model::Microstate;
    using SlotKey = typename Model::Kinetics::SlotKey;
    static constexpr bool supports_rejection{ Model::Processes::template supports_rejection<Microstate> };
    static_assert(std::unsigned_integral<SlotKey> and not std::same_as<SlotKey, bool>);
    static_assert(std::numeric_limits<SlotKey>::max() <= std::numeric_limits<RateClassKey>::max());

    explicit Simulation(Setup const&, lattice::SharedGeometry = {});
    Microstate const& microstate() const noexcept { return microstate_; }

    std::string process_settings() const { return model_.processes().settings(microstate_); }
    std::string process_name(ProcessId id) const { return model_.processes().name(id); }
    std::string kinetics_settings() const
    {
        if constexpr (requires { model_.kinetics().settings(model_.processes().categories()); })
            return model_.kinetics().settings(model_.processes().categories());
        else
            return model_.kinetics().settings();
    }
    Temperature temperature() const { return model_.kinetics().temperature(); }
    auto const& kinetics() const noexcept { return model_.kinetics(); }

    Time time() const noexcept { return time_; }
    // Populations of unsubscribed processes remain zero.
    auto const& class_counts() const noexcept { return populations_.counts(); }
    bool class_counts_enabled(ProcessId id) const noexcept { return populations_.enabled(id); }
    bool class_counts_enabled() const noexcept { return populations_.enabled(); }

    // The model and rate tree are coupled to the stored event classes.
    Model const& model() const noexcept { return model_; }
    kmc::rate_tree::Interface const& rate_tree() const noexcept { return *rate_tree_; }
    static constexpr std::size_t slot_storage_bytes_per_site{ SlotStorage<Model, policy>::bytes_per_site };
    static constexpr bool caches_site_rates{ SlotStorage<Model, policy>::caches_site_rates };
    static constexpr std::size_t site_rate_cache_bytes_per_site{ SlotStorage<Model, policy>::site_rate_cache_bytes_per_site };
    RateClassKey slot_class_key(lattice::Index index, SlotId slot) const noexcept
    {
        return slot_storage_.key(index, slot);
    }
    bool source_eligible(lattice::Index index) const { assert(index < source_eligible_.size()); return source_eligible_[index]; }
    bool site_update_queued(lattice::Index index) const { assert(index < source_eligible_.size()); return affected_sites_.contains(index); }
    bool block_update_queued(lattice::Index index) const { assert(index < source_eligible_.size()); return affected_blocks_.contains(index); }
    // Unique subscribed keys with a net population change in the most recent accepted
    // event, in first-change order. Available after accepted processing.
    auto const& changed_class_keys() const noexcept { return populations_.changes(); }

private:
    friend class simulation::Base;
    friend class simulation::RunGuard<Simulation>;
    using Populations = ClassPopulations<Model::Processes::process_count>;
    using ClassCountSelection = typename Populations::Selection;

    void prepare_run(AnalysisPlan& plan)
    {
        accepted_observers_.clear();
        rejected_observers_.clear();
        processed_observers_.clear();
        ClassCountSelection count_classes{};
        for (auto const& observer : plan)
            if (auto* events = dynamic_cast<EventObserver*>(observer.get()))
            {
                if (events->observes_accepted_selection())
                    accepted_observers_.push_back(events);
                if constexpr (supports_rejection)
                    if (events->observes_rejected_selection())
                        rejected_observers_.push_back(events);
                if (events->observes_processed())
                    processed_observers_.push_back(events);
                for (ProcessId id{ 1 }; id < count_classes.size(); ++id)
                    count_classes[id] |= events->requires_class_counts(id);
            }
        configure_class_counts(count_classes);
    }

    void finish_run() noexcept
    {
        // Observer pointers are retained only for a single invocation of run().
        accepted_observers_.clear();
        rejected_observers_.clear();
        processed_observers_.clear();
    }

    bool iterate();

    struct Selection
    {
        lattice::Index source;
        SlotId slot;
        RateClassKey class_key;
    };

    Rate site_rate(lattice::Index) const;
    Rate block_rate(lattice::Index) const;
    // A constexpr static key count describes a bounded, immutable catalogue.
    static constexpr bool fixed_catalogue = requires {
        typename std::integral_constant<std::size_t, Model::Kinetics::number_keys()>;
    };

    static_assert([] {
        if constexpr (fixed_catalogue)
            return Model::Kinetics::number_keys() > 0 and
                Model::Kinetics::number_keys() - 1 <= std::numeric_limits<SlotKey>::max();
        else
            return true;
    }(), "Fixed kinetic catalogue exceeds SlotKey capacity.");

    template <class Descriptor_>
    RateClassKey register_class(ProcessId, Descriptor_ const&);
    void configure_class_counts(ClassCountSelection const&);

    // Cached updates return a rate; uncached updates report changed slot records.
    using UpdateResult = std::conditional_t<caches_site_rates, Rate, bool>;

    template <std::size_t shell = 0>
    UpdateResult update_site_classes(lattice::Index, std::optional<lattice::Neighborhood>&);

    // Fixed keys preserve class identity when shell traversal is reversed.
    static constexpr bool partial_invalidation{fixed_catalogue and
        Model::Processes::template partial_invalidation<typename Model::Kinetics>};

    template <class Process_, class Site_>
    UpdateResult rebuild_slots(Process_ const&, ProcessId, Site_ const&, lattice::Index,
        bool eligible, bool was_eligible, std::optional<lattice::Neighborhood>&);

    template <class Process_, class Site_>
    UpdateResult update_slots(Process_ const&, ProcessId, Site_ const&,
        lattice::Neighborhood const&, std::uint64_t dirty_slots);

    template <class Process_, class Site_>
    RateClassKey classify(Process_ const&, ProcessId, Site_ const&,
        event::Location const&, RateClassKey& source_key);

    Selection select_event_slot(Rate total_rate);

    void update_all_rates();
    void update_affected_rates(std::span<lattice::Neighborhood const>);
    void update_affected_sites(std::span<lattice::Neighborhood const>);
    template <class Process_>
    void execute_event(Process_ const&, event::Record const&, lattice::Neighborhood const&);
    template <std::size_t shell = 0>
    void update_site_rate(lattice::Index, std::optional<lattice::Neighborhood>&);

    Time time_{};
    Populations populations_;
    Microstate microstate_;
    Model model_;
    std::unique_ptr<rate_tree::Interface> rate_tree_;
    SlotStorage<Model, policy> slot_storage_;
    AffectedSites affected_sites_;
    AffectedBlocks affected_blocks_;
    std::vector<bool> source_eligible_;
    std::vector<EventObserver*> accepted_observers_;
    std::vector<EventObserver*> rejected_observers_;
    std::vector<EventObserver*> processed_observers_;
};

#include "simulation_impl.hpp"

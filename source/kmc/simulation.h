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
#include "observer.h"
#include "simulation/analysis_plan.h"

#include <stop_token>

template <class Model_>
class kmc::Simulation final : public simulation::Base
{
public:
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

    std::string process_settings() const { return model_.processes().settings(); }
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
    auto const& class_counts() const noexcept { return class_counts_; }
    bool class_counts_enabled(ProcessId id) const noexcept
    {
        assert(id < class_counts_enabled_.size());
        return class_counts_enabled_[id];
    }
    bool class_counts_enabled() const noexcept
    {
        return std::ranges::any_of(class_counts_enabled_, [](bool enabled) { return enabled; });
    }

    // The model and rate tree are coupled to the stored event classes.
    Model const& model() const noexcept { return model_; }
    kmc::rate_tree::Interface const& rate_tree() const noexcept { return *rate_tree_; }
    static constexpr std::size_t slot_storage_bytes_per_site{ SlotStorage<Model>::bytes_per_site };
    static constexpr bool caches_site_rates{ SlotStorage<Model>::caches_site_rates };
    static constexpr std::size_t site_rate_cache_bytes_per_site{ SlotStorage<Model>::site_rate_cache_bytes_per_site };
    RateClassKey slot_class_key(lattice::Index index, SlotId slot) const noexcept
    {
        return slot_storage_.key(index, slot);
    }
    bool source_eligible(lattice::Index index) const { assert(index < source_eligible_.size()); return source_eligible_[index]; }
    bool site_update_queued(lattice::Index index) const { assert(index < updates_.site_queued.size()); return updates_.site_queued[index]; }
    bool block_update_queued(lattice::Index index) const { assert(index < source_eligible_.size()); return updates_.block_queued[index >> rate_tree::base_level]; }
    // Unique subscribed keys with a net population change in the most recent accepted
    // event, in first-change order. Available after accepted processing.
    auto const& changed_class_keys() const noexcept { return updates_.classes; }

private:
    friend class simulation::Base;
    auto prepare_iteration(AnalysisPlan& plan)
    {
        std::vector<EventObserver*> accepted, rejected, processed;
        decltype(class_counts_enabled_) count_classes{};
        for (auto const& observer : plan)
            if (auto* events = dynamic_cast<EventObserver*>(observer.get()))
            {
                if (events->observes_accepted_selection())
                    accepted.push_back(events);
                if constexpr (supports_rejection)
                    if (events->observes_rejected_selection())
                        rejected.push_back(events);
                if (events->observes_processed())
                    processed.push_back(events);
                for (ProcessId id{ 1 }; id < count_classes.size(); ++id)
                    count_classes[id] |= events->requires_class_counts(id);
            }
        configure_class_counts(count_classes);
        // Observer pointers are retained only for this invocation of run().
        return [this, accepted = std::move(accepted), rejected = std::move(rejected),
            processed = std::move(processed)] {
            return iterate(accepted, rejected, processed);
        };
    }

    bool iterate(std::span<EventObserver* const> accepted,
        std::span<EventObserver* const> rejected, std::span<EventObserver* const> processed);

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
    RateClassKey register_descriptor(ProcessId, Descriptor_ const&);
    void update_class_count(RateClassKey key, std::ptrdiff_t change);
    using ClassCountSelection = std::array<bool, Model::Processes::process_count + 1>;
    void configure_class_counts(ClassCountSelection const&);
    void finish_class_changes();

    template <std::size_t shell = 0>
    Rate update_site_classes(lattice::Index, std::optional<lattice::NeighborRange> = {});

    // Fixed keys preserve class identity when shell traversal is reversed.
    static constexpr bool partial_invalidation{fixed_catalogue and
        Model::Processes::template partial_invalidation<typename Model::Kinetics>};

    template <bool partial = false, class Process_, class Site_>
    Rate update_process_slots(Process_ const&, ProcessId, Site_ const&, lattice::Index,
        bool eligible, bool was_eligible, std::optional<lattice::NeighborRange>&,
        std::uint64_t dirty_slots = 0);

    template <class Process_, class Site_>
    RateClassKey classify_process_location(Process_ const&, ProcessId, Site_ const&,
        event::Location const&, RateClassKey& source_key);

    Selection select_event_slot(Rate total_rate);

    void update_all_rates();
    void update_affected_rates(event::Record const&, std::span<lattice::NeighborRange const>);
    void update_affected_sites(std::span<lattice::Index const>, std::span<lattice::NeighborRange const>);
    void update_affected_blocks();
    void execute_event(Selection const&, event::Record const&, std::optional<lattice::NeighborRange> const&);
    template <std::size_t shell = 0>
    void update_site_rate(lattice::Index, std::optional<lattice::NeighborRange>);

    void collect_affected_site(lattice::Index);
    auto collect_affected_shells(std::span<lattice::Index const>,
        std::span<lattice::NeighborRange const>);

    Time time_{};
    std::vector<std::size_t> class_counts_;
    ClassCountSelection class_counts_enabled_{};
    Microstate microstate_;
    Model model_;
    std::unique_ptr<rate_tree::Interface> rate_tree_;
    SlotStorage<Model> slot_storage_;
    struct RateUpdates
    {
        std::vector<RateClassKey> classes;
        // Only allocated when class populations are requested. A populated
        // entry records the count before this event's first change.
        std::vector<std::optional<std::size_t>> initial_counts;
        std::vector<rate_tree::BlockUpdate> blocks;
        std::vector<lattice::Index> sites;
        std::vector<bool> site_queued;
        std::vector<bool> block_queued;

        void clear()
        {
            classes.clear();
            blocks.clear();
            sites.clear();
        }

        void queue_site(lattice::Index index)
        {
            site_queued[index] = true;
            sites.push_back(index);
        }

        void queue_block(lattice::Index index)
        {
            constexpr auto mask{ (lattice::Index{ 1 } << rate_tree::base_level) - 1 };
            const auto block{ index >> rate_tree::base_level };
            if (block_queued[block])
                return;
            block_queued[block] = true;
            blocks.push_back({ index & ~mask, {}});
        }
    };

    RateUpdates updates_;
    std::vector<bool> source_eligible_;
};

#include "simulation_impl.hpp"

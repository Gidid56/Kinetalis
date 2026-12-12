#pragma once
#include <cstddef>
#include <climits>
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
    static_assert(std::unsigned_integral<SlotKey> and not std::same_as<SlotKey, bool>);
    static_assert(std::numeric_limits<SlotKey>::max() <= std::numeric_limits<RateClassKey>::max());

    explicit Simulation(Setup const&, lattice::GeometryCache* = nullptr);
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
    auto const& class_counts() const noexcept { return class_counts_; }
    bool class_counts_enabled() const noexcept { return class_counts_enabled_; }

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
    // Retained core storage, excluding the shared geometry, observers and
    // allocator overhead. Model-specific auxiliary allocations are not counted.
    std::size_t memory_bytes() const noexcept
    {
        return sizeof(*this) + microstate_.dynamic_memory_bytes() +
            slot_storage_.dynamic_memory_bytes() + rate_tree_->memory_bytes() +
            model_.kinetics().kinetic_classes().capacity() * sizeof(KineticClass) +
            class_counts_.capacity() * sizeof(std::size_t) +
            changed_class_keys_.capacity() * sizeof(RateClassKey) +
            block_updates_.capacity() * sizeof(rate_tree::BlockUpdate) +
            affected_sites_.capacity() * sizeof(lattice::Index) +
            (source_eligible_.capacity() + CHAR_BIT - 1) / CHAR_BIT +
            (site_update_queued_.capacity() + CHAR_BIT - 1) / CHAR_BIT +
            (block_update_queued_.capacity() + CHAR_BIT - 1) / CHAR_BIT;
    }

    // Class populations modified by the most recent accepted event.
    // Keys may repeat; consumers should process the final population once.
    bool source_eligible(lattice::Index index) const { return source_eligible_.at(index); }
    bool site_update_queued(lattice::Index index) const { return site_update_queued_.at(index); }
    bool block_update_queued(lattice::Index index) const { return block_update_queued_.at(index >> rate_tree::base_level); }
    auto const& changed_class_keys() const noexcept { return changed_class_keys_; }

private:
    friend class simulation::Base;
    auto prepare_iteration(AnalysisPlan& plan)
    {
        std::vector<EventObserver*> selected, processed;
        bool count_classes{};
        for (auto const& observer : plan)
            if (auto* events = dynamic_cast<EventObserver*>(observer.get()))
            {
                if (events->observes_selected()) selected.push_back(events);
                if (events->observes_processed()) processed.push_back(events);
                count_classes |= events->requires_class_counts();
            }
        configure_class_counts(count_classes);
        // Observer pointers are retained only for this invocation of run().
        return [this, selected = std::move(selected), processed = std::move(processed)] {
            return iterate(selected, processed);
        };
    }

    bool iterate(std::span<EventObserver* const> selected, std::span<EventObserver* const> processed);

    struct Selection
    {
        lattice::Index source;
        SlotId slot;
        RateClassKey class_key;
    };

    Rate site_rate(lattice::Index) const;
    Rate block_rate(lattice::Index) const;
    template <class Descriptor_>
    RateClassKey register_descriptor(ProcessId, Descriptor_ const&);
    void update_class_count(RateClassKey old_key, RateClassKey new_key);
    void configure_class_counts(bool);

    void update_site_classes(lattice::Index);

    template <class Process_, class Site_>
    void update_process_slots(Process_ const&, ProcessId, Site_ const&, lattice::Index, bool eligible);

    template <class Process_, class Site_>
    RateClassKey classify_process_slot(Process_ const&, ProcessId, Site_ const&, SlotId, RateClassKey& source_key);

    Selection select_event_slot(Rate total_rate);

    void update_all_rates();
    void update_affected_rates(event::Record const&);
    void update_site_rate(lattice::Index);

    template <std::size_t remaining_hops>
    void collect_affected_sites(lattice::Index);

    Time time_{};
    std::vector<std::size_t> class_counts_;
    bool class_counts_enabled_{};
    Microstate microstate_;
    Model model_;
    std::unique_ptr<rate_tree::Interface> rate_tree_;
    SlotStorage<Model> slot_storage_;
    std::vector<RateClassKey> changed_class_keys_;
    std::vector<rate_tree::BlockUpdate> block_updates_;
    std::vector<lattice::Index> affected_sites_;
    std::vector<bool> source_eligible_;
    std::vector<bool> site_update_queued_;
    std::vector<bool> block_update_queued_;
};

#include "simulation_impl.hpp"

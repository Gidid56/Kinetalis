#pragma once
#include <cstddef>
#include <climits>
#include <concepts>
#include <limits>
#include <type_traits>
#include <memory>
#include <optional>
#include <string>
#include <vector>
#include "simulation/base.h"
#include "model.h"
#include "event.h"
#include "rate_tree.h"
#include "setup.h"
#include "slot_storage.h"

#include <stop_token>

class kmc::Simulation : public simulation::Base
{
public:
    explicit Simulation(std::optional<simulation::Seed> seed) : simulation::Base{ seed } {}

    virtual std::string process_settings() const = 0;
    virtual std::string kinetics_settings() const = 0;
    virtual std::string process_name(ProcessId) const = 0;
    virtual Temperature temperature() const = 0;

    // Before the first selection there are no recorded rejections.
    physics::Fraction rejection_fraction() const
    {
        auto const selections{ step_ + rejections_ };
        return selections == 0 ? 0.0 : static_cast<double>(rejections_) / selections;
    }

    auto time() const { return time_; }
    virtual Kinetics const& kinetics() const noexcept = 0;
    auto const& class_counts() const noexcept { return class_counts_; }
    bool class_counts_enabled() const noexcept { return class_counts_enabled_; }

protected:
    Time time_{};
    std::size_t rejections_{};

    std::vector<std::size_t> class_counts_;
    bool class_counts_enabled_{};
};

// Microstate-specific observers can inspect a microstate without knowing its model.
namespace kmc
{
    template <class C>
    class MicrostateAccess
    {
    public:
        virtual ~MicrostateAccess() = default;
        virtual C const& microstate() const noexcept = 0;
    };

    template <class C>
    C const& microstate_of(Simulation const& simulation)
    {
        return dynamic_cast<MicrostateAccess<C> const&>(simulation).microstate();
    }
}

template <class ModelT>
class kmc::RejectionTreeSimulation final : public Simulation,
    public MicrostateAccess<typename ModelT::MicrostateType>
{
public:
    using ModelType = ModelT;
    using MicrostateType = typename ModelT::MicrostateType;
    using SlotKey = typename ModelT::KineticsType::SlotKey;
    static_assert(std::unsigned_integral<SlotKey> and not std::same_as<SlotKey, bool>);
    static_assert(std::numeric_limits<SlotKey>::max() <= std::numeric_limits<RateClassKey>::max());

    explicit RejectionTreeSimulation(Setup<ModelT> const&, lattice::GeometryCache* = nullptr);
    MicrostateType const& microstate() const noexcept override { return microstate_; }

    simulation::Status run(AnalysisPlan<ModelT>&, std::stop_token = {});
    std::string process_settings() const override { return model_.processes().settings(); }
    std::string process_name(ProcessId id) const override { return model_.processes().name(id); }
    std::string kinetics_settings() const override
    {
        if constexpr (requires { model_.kinetics().settings(model_.processes().categories()); })
            return model_.kinetics().settings(model_.processes().categories());
        else
            return model_.kinetics().settings();
    }
    Temperature temperature() const override { return model_.kinetics().temperature(); }
    Kinetics const& kinetics() const noexcept override { return model_.kinetics(); }

    // The model and rate tree are coupled to the stored event classes.
    ModelT const& model() const noexcept { return model_; }
    kmc::rate_tree::Interface const& rate_tree() const noexcept { return *rate_tree_; }
    static constexpr std::size_t slot_storage_bytes_per_site{ SlotStorage<ModelT>::bytes_per_site };
    static constexpr bool caches_site_rates{ SlotStorage<ModelT>::caches_site_rates };
    static constexpr std::size_t site_rate_cache_bytes_per_site{ SlotStorage<ModelT>::site_rate_cache_bytes_per_site };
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
    bool block_update_queued(lattice::Index index) const { return block_update_queued_.at(index >> rate_tree::baseLevel); }
    auto const& changed_class_keys() const noexcept { return changed_class_keys_; }

private:
    struct Selection
    {
        lattice::Index source;
        SlotId slot;
        RateClassKey class_key;
    };

    Rate site_rate(lattice::Index) const;
    Rate block_rate(lattice::Index) const;
    template <class Descriptor>
    RateClassKey register_descriptor(ProcessId, Descriptor const&);
    void update_class_count(RateClassKey old_key, RateClassKey new_key);
    void configure_class_counts(bool);

    void update_site_classes(lattice::Index);

    template <class P, class Site>
    void update_process_slots(P const&, ProcessId, Site const&, lattice::Index, bool eligible);

    template <class P, class Site>
    RateClassKey classify_process_slot(P const&, ProcessId, Site const&, SlotId, RateClassKey& source_key);

    Selection select_event_slot(Rate total_rate);

    void update_all_rates();
    void update_affected_rates(event::Record const&);
    void update_site_rate(lattice::Index);

    template <std::size_t RemainingHops>
    void collect_affected_sites(lattice::Index);

    MicrostateType microstate_;
    ModelT model_;
    std::unique_ptr<rate_tree::Interface> rate_tree_;
    SlotStorage<ModelT> slot_storage_;
    std::vector<RateClassKey> changed_class_keys_;
    std::vector<rate_tree::BlockUpdate> block_updates_;
    std::vector<lattice::Index> affected_sites_;
    std::vector<bool> source_eligible_;
    std::vector<bool> site_update_queued_;
    std::vector<bool> block_update_queued_;
};

#include "simulation_impl.hpp"

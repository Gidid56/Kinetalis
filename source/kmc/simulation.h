#pragma once
#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <vector>
#include "simulation/base.h"
#include "model.h"
#include "event.h"
#include "rate_tree.h"
#include "setup.h"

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

// Configuration-specific observers can inspect a configuration without knowing its model.
namespace kmc
{
    template <class C>
    class ConfigurationAccess
    {
    public:
        virtual ~ConfigurationAccess() = default;
        virtual C const& configuration() const noexcept = 0;
    };

    template <class C>
    C const& configuration_of(Simulation const& simulation)
    {
        return dynamic_cast<ConfigurationAccess<C> const&>(simulation).configuration();
    }
}

template <class ModelT>
class kmc::RejectionTreeSimulation final : public Simulation,
    public ConfigurationAccess<typename ModelT::ConfigurationType>
{
public:
    using ModelType = ModelT;
    using ConfigurationType = typename ModelT::ConfigurationType;

    explicit RejectionTreeSimulation(Setup<ModelT> const&, lattice::GeometryCache* = nullptr);
    ConfigurationType const& configuration() const noexcept override { return configuration_; }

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

    // The model and rate tree are coupled to the cached site and class rates.
    ModelT const& model() const noexcept { return model_; }
    kmc::rate_tree::Interface const& rate_tree() const noexcept { return *rate_tree_; }
    auto const& slot_class_keys() const noexcept { return slot_class_keys_; }
    // Class populations modified by the most recent accepted event.
    // Keys may repeat; consumers should process the final population once.
    bool source_eligible(lattice::Index index) const { return site_flags_.at(index).source_eligible; }
    bool site_update_queued(lattice::Index index) const { return site_flags_.at(index).update_queued; }
    bool block_update_queued(lattice::Index index) const { return block_update_queued_.at(index >> rate_tree::baseLevel); }
    auto const& changed_class_keys() const noexcept { return changed_class_keys_; }

private:
    struct Selection
    {
        lattice::Index source;
        SlotId slot;
        RateClassKey class_key;
    };

    Rate block_rate(lattice::Index);
    template <class Descriptor>
    RateClassKey register_descriptor(ProcessId, Descriptor const&);
    void set_class_key(std::size_t, RateClassKey);
    void configure_class_counts(bool);

    Rate update_site_classes(lattice::Index);

    template <class P, class Site>
    Rate update_process_slots(P const&, ProcessId, Site const&, lattice::Index, std::size_t first, bool eligible);

    template <class P, class Site>
    RateClassKey classify_process_slot(P const&, ProcessId, Site const&, lattice::Index, SlotId, RateClassKey& source_key);

    Selection select_event_slot(Rate total_rate);

    void update_all_rates();
    void update_affected_rates(event::Record const&);
    void update_site_rate(lattice::Index);

    template <std::size_t RemainingHops>
    void collect_affected_sites(lattice::Index);

    struct SiteFlags
    {
        bool source_eligible : 1 {};
        bool update_queued : 1 {};
    };

    ConfigurationType configuration_;
    ModelT model_;
    std::unique_ptr<rate_tree::Interface> rate_tree_;
    Rates site_rates_;
    RateClassKeys slot_class_keys_;
    std::vector<RateClassKey> changed_class_keys_;
    std::vector<rate_tree::BlockUpdate> block_updates_;
    std::vector<lattice::Index> affected_sites_;
    std::vector<SiteFlags> site_flags_;
    std::vector<bool> block_update_queued_;
};

#include "simulation_impl.hpp"

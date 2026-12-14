#pragma once
#include <cstddef>
#include <cstdint>
#include <deque>
#include <map>
#include <string>
#include <string_view>
#include <vector>
#include "dealloying/types.h"
#include "dealloying/model.h"
#include "phases.h"
#include "kmc/observers/surface.h"
#include "event_flux.h"
#include "utility/enums.h"

#include <optional>

class studies::dealloying::analysis::Regime : public kmc::Observer<Simulation>
{
public:

    using Model = dealloying::Model;

    enum class Condition : std::uint8_t
    {
        none = 0,
        bifurcated = 1 << 0,
        porous = 1 << 1,
        coarsening = 1 << 2,
        passivated = 1 << 3,
        arrested = 1 << 4,
    };

    MAGIC_ENUM_DEFINE_FRIEND_BITWISE_OPERATORS(Condition);

    explicit Regime(std::filesystem::path const& root = {})
        : phases_{ root },
          surface_{ root },
          event_flux_{ root },
          root_{ root }
    {}

    auto& set_save_lattice(bool enabled)
    {
        save_lattice_ = enabled;
        return *this;
    }

    auto& set_stop_conditions(Condition conditions)
    {
        stop_conditions_ = conditions;
        marker_conditions_ |= conditions;
        return *this;
    }

    auto& set_marker_conditions(Condition conditions)
    {
        marker_conditions_ |= conditions;
        return *this;
    }

    auto& set_lookback_period(Condition condition, Fraction fraction)
    {
        lookback_periods_.at(condition) = fraction;
        return *this;
    }

    auto& set_threshold(Condition condition, double threshold)
    {
        thresholds_.at(condition) = threshold;
        return *this;
    }

    auto reached_conditions() const { return reached_conditions_; }
    auto& snapshots() const { return snapshots_; }

    bool has_reached(Condition conditions) const
    {
        return (reached_conditions_ & conditions) != Condition::none;
    }

    bool stop_requested(Simulation const&) const override { return has_reached(stop_conditions_); }
    bool observes_selected() const override { return true; }
    bool observes_rejected_selection() const override { return false; }
    bool observes_processed() const override { return true; }
    bool observes_stopping() const override { return stop_conditions_ != Condition::none; }

    auto& phases() const { return phases_; }
    auto& surface() const { return surface_; }
    auto& event_flux() const { return event_flux_; }

    void describe(simulation::Observables& out) const override
    {
        auto conditions = magic_enum::enum_flags_name(reached_conditions_);
        out.scalar("Dealloying regime", conditions.empty() ? "None" : conditions);
        phases_.describe(out);
        surface_.describe(out);
        event_flux_.describe(out);
    }


private:
    std::string_view name() const override { return "regime"; }
    bool requires_class_counts() const override
    {
        return (marker_conditions_ & Condition::arrested) != Condition::none;
    }
    std::string settings() const override;

    void initialize(Simulation const&) override;
    void observe_selected(kmc::event::Record const&) override;
    void observe_processed(kmc::event::Record const&) override;
    void snapshot(Simulation const&) override;
    void finalize(Simulation const&) override;

    auto lookback_start_step(Condition) const;
    bool has_lookback(Condition) const;
    auto lookback(Condition) const;
    void record(Condition);

    bool meets(Condition, double radius_to_length) const;
    bool is_porous() const;
    bool is_coarsening() const;
    bool is_passivated() const;
    bool is_arrested() const;

    std::optional<double> passivation_factor_;
    Volume lattice_volume_{};

    double max_surface_excess_{};

    Phases phases_;
    kmc::observers::Surface<Simulation> surface_;
    EventFlux event_flux_;

    Condition stop_conditions_{}, marker_conditions_{},
        observer_conditions_{}, reached_conditions_{};

    enums::array<Condition, std::optional<Phases::Data>> snapshots_{};

    std::deque<Phases::Data> history_;
    enums::array<Condition, std::optional<double>> thresholds_{};
    enums::array<Condition, std::optional<Fraction>> lookback_periods_{};

    bool save_lattice_{};

    //std::map<lattice::Phase, std::vector<std::size_t>> phasesByLayers_;
    std::filesystem::path root_;
};

#pragma once
#include <cstddef>
#include <cstdint>
#include <deque>
#include <array>
#include <filesystem>
#include <string>
#include <string_view>
#include "dealloying/types.h"
#include "dealloying/model.h"
#include "phases.h"
#include "event_flux.h"
#include "kmc/observers/surface.h"
#include "utility/enums.h"

#include <optional>

class study::dealloying::analysis::Regime : public kmc::Observer<Simulation>
{
public:
    using Model = dealloying::Model;
    using Count = std::int64_t;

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

    // Optional independent, fixed-step flux observer for arrest detection.
    class ArrestFlux;

    explicit Regime(std::filesystem::path const& root = {});

    Regime& set_save_detailed_history(bool);

    auto& set_save_lattice(bool enabled)
    {
        save_lattice_ = enabled;
        return *this;
    }

    auto& set_save_pore_history(bool enabled)
    {
        save_pore_history_ = enabled;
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

    auto const& phases() const { return phases_; }
    auto const& surface() const { return surface_; }
    auto const& event_flux() const { return event_flux_; }

    bool has_reached(Condition conditions) const
    {
        return (reached_conditions_ & conditions) != Condition::none;
    }

    bool stop_requested(Simulation const&) const override { return has_reached(stop_conditions_); }
    bool observes_selected() const override { return true; }
    bool observes_rejected_selection() const override { return false; }
    bool observes_processed() const override { return true; }
    bool observes_stopping() const override { return stop_conditions_ != Condition::none; }

    Count pore_sites() const noexcept { return phases_.count(Phases::Phase::pore); }
    Count pristine_sites() const noexcept { return phases_.count(Phases::Phase::pristine); }
    Count broken_bonds() const noexcept { return surface_.bonds(); }
    std::optional<Count> surface_sites() const noexcept
    {
        if (surface_.counts_sites())
            return surface_.sites();
        return std::nullopt;
    }
    Fraction pore_fraction() const;
    Fraction pristine_fraction() const;
    Length pore_length() const;
    Length solid_length() const;
    auto dissolution_flux() const noexcept { return arrest_event_flux().last_data()[Event::dissolution].value; }
    auto maximum_dissolution_flux() const noexcept { return arrest_event_flux().last_data()[Event::dissolution].maximum; }
    std::optional<double> relative_dissolution_flux() const;
    double maximum_surface_excess() const noexcept { return max_surface_excess_; }

    void describe(simulation::Observables&) const override;


private:
    std::string_view name() const override { return "regime"; }
    bool detects_arrest() const
    {
        return (marker_conditions_ & Condition::arrested) != Condition::none;
    }
    bool measures_flux() const { return save_detailed_history_ or (detects_arrest() and not arrest_flux_); }
    EventFlux const& arrest_event_flux() const noexcept { return arrest_flux_ ? *arrest_flux_ : event_flux_; }
    bool requires_class_counts(kmc::ProcessId id) const override
    {
        return measures_flux() and event_flux_.requires_class_counts(id);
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
    void record(Condition, Phases::Data const&);
    void update_conditions(Simulation const&, double radius_to_length);
    void update_history();

    bool meets(Condition, double radius_to_length) const;
    bool is_porous() const;
    bool is_coarsening() const;
    bool is_passivated() const;
    bool is_arrested() const;

    std::optional<double> passivation_factor_;
    Volume lattice_volume_{};

    double max_surface_excess_{};

    Simulation const* simulation_{};
    Phases phases_;
    kmc::observer::Surface<Simulation> surface_;
    EventFlux event_flux_;
    EventFlux const* arrest_flux_{}; // Owned by the same analysis plan, if configured.
    kmc::Snapshot last_snapshot_{};

    Condition stop_conditions_{}, marker_conditions_{}, reached_conditions_{};

    enums::array<Condition, std::optional<Phases::Data>> snapshots_{};

    struct HistoryEntry
    {
        simulation::Step step{};
        Length solid_length{};
    };
    std::deque<HistoryEntry> history_;
    enums::array<Condition, std::optional<double>> thresholds_{};
    enums::array<Condition, std::optional<Fraction>> lookback_periods_{};

    bool save_lattice_{}, save_pore_history_{}, save_detailed_history_{};
    std::filesystem::path root_;
};

// Reuses the ordinary observer resolution and flux integration without
// coupling the arrest check to the morphology/history snapshot schedule.
class study::dealloying::analysis::Regime::ArrestFlux final : public EventFlux
{
public:
    explicit ArrestFlux(Regime&);

    void initialize(Simulation const&) override;
    void snapshot(Simulation const&) override;

private:
    std::string_view name() const override { return "arrest_flux"; }
    Regime& regime_;
    simulation::Step window_start_{};
};

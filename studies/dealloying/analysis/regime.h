#pragma once
#include <cstddef>
#include <cstdint>
#include <deque>
#include <array>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>
#include "dealloying/types.h"
#include "dealloying/model.h"
#include "phases.h"
#include "utility/enums.h"

#include <optional>

class studies::dealloying::analysis::Regime : public kmc::Observer<Simulation>
{
public:

    using Model = dealloying::Model;
    using Count = std::size_t;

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
        : root_{ root }
    {}

    auto& set_save_lattice(bool enabled)
    {
        save_lattice_ = enabled;
        return *this;
    }

    // Retain the pore columns required by amplitude-profile postprocessing.
    // Detailed phase histories belong to the standalone Phases observer.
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

    bool has_reached(Condition conditions) const
    {
        return (reached_conditions_ & conditions) != Condition::none;
    }

    bool stop_requested(Simulation const&) const override { return has_reached(stop_conditions_); }
    bool observes_selected() const override { return true; }
    bool observes_rejected_selection() const override { return false; }
    bool observes_processed() const override { return true; }
    bool observes_stopping() const override { return stop_conditions_ != Condition::none; }

    Count pore_sites() const noexcept { return pore_sites_; }
    Count pristine_sites() const noexcept { return pristine_sites_; }
    Count broken_bonds() const noexcept { return broken_bonds_; }
    std::optional<Count> surface_sites() const noexcept { return surface_sites_; }
    Fraction pore_fraction() const;
    Fraction pristine_fraction() const;
    Length pore_length() const;
    Length solid_length() const;
    auto dissolution_flux() const noexcept { return dissolution_flux_; }
    auto maximum_dissolution_flux() const noexcept { return maximum_dissolution_flux_; }
    std::optional<double> relative_dissolution_flux() const;
    double maximum_surface_excess() const noexcept { return max_surface_excess_; }

    void describe(simulation::Observables&) const override;


private:
    std::string_view name() const override { return "regime"; }
    bool detects_arrest() const
    {
        return (marker_conditions_ & Condition::arrested) != Condition::none;
    }
    bool requires_class_counts(kmc::ProcessId id) const override
    {
        return detects_arrest() and Model::Processes::categories()[id - 1] == Event::dissolution;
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

    Length correlation_length(Count population, Count correlation) const;
    Phases::Data capture_phases(Simulation const&) const;
    template <bool insert>
    void update_occupation(lattice::Index);
    void integrate_dissolution(kmc::RateClassKey, kmc::Time);
    void update_dissolution_flux(kmc::Time);

    bool meets(Condition, double radius_to_length) const;
    bool is_porous() const;
    bool is_coarsening() const;
    bool is_passivated() const;
    bool is_arrested() const;

    std::optional<double> passivation_factor_;
    Volume lattice_volume_{};

    double max_surface_excess_{};

    Simulation const* simulation_{};
    std::vector<bool> pristine_;
    Count site_count_{}, pore_sites_{}, pristine_sites_{}, broken_bonds_{};
    Count total_degree_{}, solid_degree_{};
    std::optional<Count> surface_sites_;
    lattice::Distance neighbor_cutoff_{};
    kmc::Snapshot last_snapshot_{};
    Length pore_length_{}, solid_length_{};

    struct Population
    {
        Count count{};
        kmc::Time last_change{};
        bool dissolution{};
    };
    std::array<Population, Model::Kinetics::number_keys()> populations_{};
    kmc::Time interval_start_{};
    physics::SignedNumber dissolution_integral_{};
    std::optional<kmc::Rate> dissolution_flux_;
    kmc::Rate maximum_dissolution_flux_{};

    Condition stop_conditions_{}, marker_conditions_{},
        observer_conditions_{}, reached_conditions_{};

    enums::array<Condition, std::optional<Phases::Data>> snapshots_{};

    struct HistoryEntry
    {
        simulation::Step step{};
        Length solid_length{};
    };
    std::deque<HistoryEntry> history_;
    enums::array<Condition, std::optional<double>> thresholds_{};
    enums::array<Condition, std::optional<Fraction>> lookback_periods_{};

    bool save_lattice_{}, save_pore_history_{};
    std::filesystem::path root_;
};

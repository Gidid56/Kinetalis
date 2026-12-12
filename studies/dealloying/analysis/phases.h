#pragma once
#include <array>
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>
#include "kmc/event.h"
#include "kmc/observer.h"
#include <filesystem>
#include "dealloying/model.h"
#include "lattice/types.h"
#include "utility/enums.h"

namespace studies::dealloying::analysis { class Phases; }

class studies::dealloying::analysis::Phases : public kmc::Observer<Simulation>
{
public:

    using Model = dealloying::Model;
    using Microstate = Model::Microstate;
    enum class Phase
    {
        pore,
        solid,
        pristine,
        silver,
    };

    using Count = std::size_t;

    static constexpr std::array active_phases{
        Phase::pore,
        Phase::solid,
        Phase::pristine,
        Phase::silver,
    };

    struct Data : public kmc::Snapshot
    {
        enums::array<Phase, physics::Fraction> fractions{};
        enums::array<Phase, physics::quantity::Length> correlation_lengths{};
    };

    static constexpr Coordination max_coordination{ 12 };

    explicit Phases(std::filesystem::path const& root = {}) : root_{ root } {}

    bool is_phase(Microstate::Site const&, Phase) const;

    void initialize(Simulation const&) override;
    void snapshot(Simulation const&) override;

    Subscription subscriptions() const override
    {
        return Subscription::snapshot | Subscription::selected | Subscription::processed;
    }

    void observe_selected(kmc::event::Record const&) override;
    void observe_processed(kmc::event::Record const&) override;

    auto count(Phase const phase) const { return counts_.at(phase); }
    auto correlation_count(Phase phase) const { return correlation_.at(phase); }
    auto fraction(Phase phase) const { return last_data_.fractions.at(phase); }
    auto correlation_length(Phase phase) const { return last_data_.correlation_lengths.at(phase); }
    auto& microstate() const { return *crystal_; }

    auto& last_data() const { return last_data_; }

    void describe(simulation::Observables& out) const override
    {
        auto& fractions = out.plot("Phase fractions", simulation::ObservableKind::history, "Fraction");
        for (auto phase : active_phases)
            fractions.curves.push_back({std::string{magic_enum::enum_name(phase)}, {}, {fraction(phase).value()}});
        auto& lengths = out.plot("Phase correlation lengths", simulation::ObservableKind::history,
            "Correlation length", "nm", {}, {}, true, true);
        for (auto phase : active_phases)
            lengths.curves.push_back({std::string{magic_enum::enum_name(phase)}, {},
                {correlation_length(phase).value() / 1e-9}});
    }


protected:
    Phases::Data last_data_{};

private:
    std::string_view name() const override { return "phases"; }
    std::string settings() const override;

    physics::quantity::Length calculate_correlation_length(Phase phase);

    Microstate const* crystal_{};
    std::vector<bool> pristine_;
    void update(kmc::event::Record const&, bool add);
    Count phase_neighbor_count(Microstate::Site const&, Phase) const;

    enums::array<Phase, Count> counts_{}, correlation_{};

    lattice::Distance neighbor_cutoff_{};
    std::size_t site_count_{};
    std::filesystem::path root_;
};

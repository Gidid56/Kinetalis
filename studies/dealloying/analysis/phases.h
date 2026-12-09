#pragma once
#include <array>
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>
#include "kmc/event.h"
#include "output/writer.h"
#include "dealloying/model.h"
#include "lattice/types.h"
#include "utility/enums.h"

namespace studies::dealloying::analysis { class Phases; }

class studies::dealloying::analysis::Phases : public output::Writer
{
public:
    using ModelType = Model;
    using Microstate = Model::MicrostateType;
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

    struct Data : public kmc::Observer::Snapshot
    {
        enums::array<Phase, physics::Fraction> fractions{};
        enums::array<Phase, physics::quantity::Length> correlation_lengths{};
    };

    static constexpr Coordination max_coordination{ 12 };

    using Writer::Writer;

    bool is_phase(Microstate::Site const&, Phase) const;

    void capture_init(kmc::Simulation const&) override;
    void capture_snapshot(kmc::Simulation const&) override;

    Subscription subscriptions() const override
    {
        return Writer::subscriptions() | Subscription::selected | Subscription::processed;
    }

    void observe_selected(kmc::event::Record const&) override;
    void observe_processed(kmc::event::Record const&) override;

    void write_init(kmc::Simulation const&) override;
    void write_snapshot(kmc::Simulation const&) override;

    auto count(Phase const phase) const { return counts_.at(phase); }
    auto correlation_count(Phase phase) const { return correlation_.at(phase); }
    auto fraction(Phase phase) const { return last_data_.fractions.at(phase); }
    auto correlation_length(Phase phase) const { return last_data_.correlation_lengths.at(phase); }
    auto& microstate() const { return *crystal_; }

    auto& last_data() const { return last_data_; }

protected:
    Phases::Data last_data_{};

private:
    std::string_view name() const override { return "phases"; }
    std::string settings() const override;

    physics::quantity::Length calculate_correlation_length(Phase phase);

    Microstate const* crystal_{};
    std::vector<bool> pristine_;
    std::array<chemistry::Element, kmc::event::Location::capacity> before_{};
    void update(kmc::event::Record const&, bool add);
    Count phase_neighbor_count(Microstate::Site const&, Phase) const;

    enums::array<Phase, Count> counts_{}, correlation_{};

    lattice::Distance neighbor_cutoff_{};
    physics::quantity::Area outer_surface_area_{};
    std::size_t site_count_{};
};

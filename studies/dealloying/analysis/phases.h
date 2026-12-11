#pragma once
#include <array>
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>
#include "kmc/event.h"
#include "kmc/observers/writer.h"
#include "dealloying/model.h"
#include "lattice/types.h"
#include "utility/enums.h"

namespace studies::dealloying::analysis { class Phases; }

class studies::dealloying::analysis::Phases : public kmc::observers::Writer<SimulationType>
{
public:
    using ModelType = Model;
    using MicrostateType = Model::MicrostateType;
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

    bool is_phase(MicrostateType::Site const&, Phase) const;

    void capture_init(SimulationType const&) override;
    void capture_snapshot(SimulationType const&) override;

    Subscription subscriptions() const override
    {
        return Writer::subscriptions() | Subscription::selected | Subscription::processed;
    }

    void observe_selected(kmc::event::Record const&) override;
    void observe_processed(kmc::event::Record const&) override;

    void write_init(SimulationType const&) override;
    void write_snapshot(SimulationType const&) override;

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

    MicrostateType const* crystal_{};
    std::vector<bool> pristine_;
    void update(kmc::event::Record const&, bool add);
    Count phase_neighbor_count(MicrostateType::Site const&, Phase) const;

    enums::array<Phase, Count> counts_{}, correlation_{};

    lattice::Distance neighbor_cutoff_{};
    std::size_t site_count_{};
};

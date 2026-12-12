#pragma once
#include <string_view>
#include "dealloying/types.h"
#include "dealloying/model.h"
#include "kmc/observer.h"
#include <filesystem>

#include <numbers>

namespace studies::dealloying::analysis { class PoreExtent; }

// Directional support of an initially single-vacancy pore in an aligned fcc box.
// These are support distances from the initial vacancy, not volumetric radii.
// The mean over eight opposite directions is the mean of four half-widths.
// Snapshot only: all currently vacant sites contribute, including detached vacancies.
// Once a vacancy enters the boundary margin, subsequent measurements remain invalid.
class studies::dealloying::analysis::PoreExtent : public kmc::Observer<SimulationType>
{
public:

    using ModelType = Model;

    explicit PoreExtent(std::filesystem::path const& root = {}) : root_{ root } {}

    static constexpr math::Matrix<8, 3, int> directions{
        math::Vector<2, int>{ 1, -1 }.cartesian_product()
    };

    static constexpr auto normals{ directions / std::numbers::sqrt3 };

    struct Data
    {
        math::Vector<directions.size(), lattice::Displacement> radii{};
        bool valid{};
    };

    auto const& last_data() const { return last_data_; }

    void describe(simulation::Observables& out) const override
    {
        auto& plot = out.plot("Directional pore extent", simulation::ObservableKind::history,
            "Support distance", "nm");
        for (std::size_t i{}; i < directions.size(); ++i)
            plot.curves.push_back({std::format("Direction {}", i + 1), {},
                {last_data_.valid ? last_data_.radii[i].value() / 1e-9 : std::numeric_limits<double>::quiet_NaN()}});
    }


private:
    Subscription subscriptions() const override { return Subscription::snapshot; }
    std::string_view name() const override { return "pore_extent"; }

    void initialize(SimulationType const&) override;
    void snapshot(SimulationType const&) override;

    lattice::Position origin_{};
    bool boundary_reached_{};
    Data last_data_{};
    std::filesystem::path root_;
};

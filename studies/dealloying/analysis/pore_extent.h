#pragma once
#include <string_view>
#include "dealloying/types.h"
#include "dealloying/model.h"
#include "kmc/observers/writer.h"

#include <numbers>

namespace studies::dealloying::analysis { class PoreExtent; }

// Directional support of an initially single-vacancy pore in an aligned fcc box.
// These are support distances from the initial vacancy, not volumetric radii.
// The mean over eight opposite directions is the mean of four half-widths.
// Snapshot only: all currently vacant sites contribute, including detached vacancies.
// Once a vacancy enters the boundary margin, subsequent measurements remain invalid.
class studies::dealloying::analysis::PoreExtent : public kmc::observers::Writer<SimulationType>
{
public:
    using ModelType = Model;

    using Writer::Writer;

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

private:
    std::string_view name() const override { return "pore_extent"; }

    void capture_init(SimulationType const&) override;
    void capture_snapshot(SimulationType const&) override;
    void write_init(SimulationType const&) override;
    void write_snapshot(SimulationType const&) override;

    lattice::Position origin_{};
    bool boundary_reached_{};
    Data last_data_{};
};

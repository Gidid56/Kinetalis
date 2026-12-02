#pragma once
#include "lattice/types.h"
#include "output/writer.h"

namespace studies::dealloying::analysis { class PoreExtent; }

// Directional support of an initially single-vacancy pore in an aligned fcc box.
// Snapshot only: all currently vacant sites contribute, including detached vacancies.
class studies::dealloying::analysis::PoreExtent : public output::Writer
{
public:
    using Writer::Writer;

    static constexpr std::array directions{
        lattice::Indices{ 1, 1, 1 },
        lattice::Indices{ 1, 1, -1 },
        lattice::Indices{ 1, -1, 1 },
        lattice::Indices{ -1, 1, 1 },
        lattice::Indices{ -1, -1, -1 },
        lattice::Indices{ -1, -1, 1 },
        lattice::Indices{ -1, 1, -1 },
        lattice::Indices{ 1, -1, -1 },
    };

    struct Data
    {
        std::array<lattice::Displacement, directions.size()> radii{};
        bool valid{};
    };

    auto const& last_data() const { return last_data_; }

private:
    std::string_view name() const override { return "pore_extent"; }

    void capture_init(kmc::Simulation const&) override;
    void capture_snapshot(kmc::Simulation const&) override;
    void write_init(kmc::Simulation const&) override;
    void write_snapshot(kmc::Simulation const&) override;

    lattice::Position origin_{};
    bool boundary_reached_{};
    Data last_data_{};
};

#include "pch.h"

#include "pore_extent.h"

#include "kmc/simulation.h"
#include "lattice/lattice.h"
#include "utility/file.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

using namespace utility::file;
using enum utility::file::Type;
using namespace studies::dealloying::analysis;

void PoreExtent::capture_init(kmc::Simulation const& kmc)
{
    auto const& lattice{ kmc.lattice() };
    if (lattice.unit_cell().bravais() != lattice::Bravais::cF or
        lattice.miller_indices() != lattice::Indices::unit_z() or
        not lattice.shape().is_rectangular() or
        lattice.periodic_boundaries() != (math::Axis::x | math::Axis::y | math::Axis::z))
        throw std::invalid_argument{
            "Pore extent requires an aligned, fully periodic fcc box."
        };

    lattice::Site const* seed{};
    for (auto const& site : lattice.sites())
    {
        if (site.is_occupied())
            continue;
        if (seed)
            throw std::invalid_argument{ "Pore extent requires exactly one initial vacancy." };
        seed = &site;
    }
    if (not seed)
        throw std::invalid_argument{ "Pore extent requires exactly one initial vacancy." };

    origin_ = seed->position();
    boundary_reached_ = false;
    last_data_ = {};
}

void PoreExtent::capture_snapshot(kmc::Simulation const& kmc)
{
    last_data_ = {};
    if (boundary_reached_)
        return;

    auto const& lattice{ kmc.lattice() };
    auto const& box{ lattice.shape() };
    auto const margin{ lattice.unit_cell().next_neighbor_distance().value() };
    auto const inv_sqrt3{ 1.0 / std::sqrt(3.0) };
    bool found{};

    for (auto const& site : lattice.sites())
    {
        if (site.is_occupied())
            continue;

        // Do not interpret a pore close to a periodic face using wrapped positions.
        auto const centered{ site.position() - box.center() };
        for (std::size_t axis{}; axis < 3; ++axis)
            if (std::abs(centered[axis].value()) >=
                box.parameters()[axis].value() / 2 - margin)
            {
                boundary_reached_ = true;
                last_data_ = {};
                return;
            }

        auto const r{ site.position() - origin_ };
        auto const x{ r.x() }, y{ r.y() }, z{ r.z() };
        std::array const projections{
            (x + y + z) * inv_sqrt3,
            (x + y - z) * inv_sqrt3,
            (x - y + z) * inv_sqrt3,
            (-x + y + z) * inv_sqrt3,
            (-x - y - z) * inv_sqrt3,
            (-x - y + z) * inv_sqrt3,
            (-x + y - z) * inv_sqrt3,
            (x - y - z) * inv_sqrt3,
        };

        for (std::size_t i{}; i < directions.size(); ++i)
            last_data_.radii[i] = found
                ? std::max(last_data_.radii[i], projections[i])
                : projections[i];
        found = true;
    }
    last_data_.valid = found;
}

void PoreExtent::write_init(kmc::Simulation const&)
{
    std::string header{ default_header };
    header += ",valid,r_111_ppp/nm,r_111_ppm/nm,r_111_pmp/nm,r_111_mpp/nm"
              ",r_111_mmm/nm,r_111_mmp/nm,r_111_mpm/nm,r_111_pmm/nm\n";
    write<csv>(writer_path(), header);
}

void PoreExtent::write_snapshot(kmc::Simulation const& kmc)
{
    std::string line{ std::format("{},{:v:},{}", kmc.step(), kmc.time(),
        static_cast<int>(last_data_.valid)) };
    for (auto const& radius : last_data_.radii)
    {
        if (last_data_.valid)
            std::format_to(std::back_inserter(line), ",{:v:nm}", radius);
        else
            line += ',';
    }
    append<csv>(writer_path(), line += '\n');
}

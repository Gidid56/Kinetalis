#include "pch.h"

#include "pore_extent.h"

#include "kmc/simulation.h"
#include "utility/file.h"

#include <algorithm>
#include <iterator>
#include <ranges>
#include <stdexcept>

using namespace utility::file;
using enum utility::file::Type;
using namespace studies::dealloying::analysis;

void PoreExtent::capture_init(kmc::Simulation const& kmc)
{
    auto const& crystal{ dynamic_cast<kmc::RejectionTreeSimulation<Model> const&>(kmc).configuration() };
    auto const& lattice{ crystal.geometry() };
    if (lattice.unit_cell().bravais() != lattice::Bravais::cF or
        lattice.orientation() != lattice::Indices::unit_z() or
        not lattice.shape().is_rectangular() or
        lattice.periodic_boundaries() != (math::Axis::x | math::Axis::y | math::Axis::z))
        throw std::invalid_argument{
            "Pore extent requires an aligned, fully periodic fcc box."
        };

    auto const sites{ crystal.sites() };
    auto const seed{ std::ranges::find_if(sites, [](auto site) { return site.is_vacant(); }) };
    if (seed == sites.end() or
        std::ranges::find_if(std::next(seed), sites.end(), [](auto site) { return site.is_vacant(); }) !=
            sites.end())
        throw std::invalid_argument{ "Pore extent requires exactly one initial vacancy." };

    origin_ = (*seed).position();
    boundary_reached_ = false;
    last_data_ = {};
}

void PoreExtent::capture_snapshot(kmc::Simulation const& kmc)
{
    last_data_ = {};
    if (boundary_reached_)
        return;

    auto const& crystal{ dynamic_cast<kmc::RejectionTreeSimulation<Model> const&>(kmc).configuration() };
    auto const& lattice{ crystal.geometry() };
    auto const& box{ lattice.shape() };
    auto const margin{ lattice.unit_cell().nearest_neighbor_distance() };
    auto const limit{ box.parameters().to<lattice::Displacement>() / 2 -
                      lattice::Displacement{ margin } };
    bool found{};

    for (auto const& site : crystal.sites() | std::views::filter([](auto site) { return site.is_vacant(); }))
    {
        // Do not interpret a pore close to a periodic face using wrapped positions.
        auto const centered{ abs(site.position() - box.center()) };
        if (std::ranges::mismatch(centered, limit, [](auto a, auto b) { return a < b; }).in1 != centered.end())
        {
            boundary_reached_ = true;
            last_data_ = {};
            return;
        }

        auto const projections{ normals.dot(site.position() - origin_) };
        if (found)
            std::ranges::transform(last_data_.radii, projections, last_data_.radii.begin(),
                [](auto const& a, auto const& b) { return std::max(a, b); });
        else
            last_data_.radii = projections;
        found = true;
    }
    last_data_.valid = found;
}

void PoreExtent::write_init(kmc::Simulation const&)
{
    std::string header{ default_header };
    header += ",valid";
    for (auto const& direction : directions)
    {
        header += ",r_111_";
        for (auto component : direction)
            header += component > 0 ? 'p' : 'm';
        header += "/nm";
    }
    write<csv>(writer_path(), header += '\n');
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

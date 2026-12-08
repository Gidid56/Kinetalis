#include "pch.h"

#include "lattice.h"

#include "simulation/random_engine.h"

#include <cstdint>

using physics::Fraction;
using namespace physics::unit::literals;

using namespace lattice;
using chemistry::Element;
using chemistry::Composition;

Lattice::Lattice(AtomicUnitCell const& unit_cell, Indices miller_indices)
    : unit_cell_{ unit_cell },
      geometry_{ unit_cell.geometry(), miller_indices }
{}

void Lattice::construct_sites()
{
    geometry_.construct_sites();
    sites_.reserve(geometry_.sites().size());
    for (auto const& site : geometry_.sites())
        sites_.emplace_back(site.position(), unit_cell_.sites()[site.basis_index()].atom.element, site.index());
}

void Lattice::construct_neighbor_list()
{
    geometry_.construct_neighbor_list();

    for (auto& site : sites_)
    {
        auto const neighbors{ geometry_.neighbors(site.index()) };
        if (neighbors.size() > std::numeric_limits<Coordination>::max())
            throw std::overflow_error{ "Increase lattice::Coordination size." };
        auto offset{ geometry_.topology().offset(site.index()) };
        for (auto index : neighbors)
            site.insert(&sites_[index], offset++);
    }
    sites_.shrink_to_fit();
}

void Lattice::fill(Element element)
{
    master_alloy_ = Composition{ element };

    for (auto& site : sites_)
        site.set_element(*this, element);
}

void Lattice::fill(simulation::RandomEngine& rng, Composition const& composition)
{
    master_alloy_ = composition;

    for (auto& site : sites_)
        site.set_element(*this, rng.element(composition));
}

void Lattice::fill(Element element, Shape const& shape, bool place_inside)
{
    for (auto& site : sites_)
    {
        if (place_inside == shape.contains(site.position()))
        {
            site.set_element(*this, element);
        }
    }
}

void Lattice::fill(
    simulation::RandomEngine& rng,
    Composition const& composition,
    Shape const& shape,
    bool place_inside)
{
    for (auto& site : sites_)
    {
        if (place_inside == shape.contains(site.position()))
        {
            site.set_element(*this, rng.element(composition));
        }
    }
}

void Lattice::fill_exact(
    simulation::RandomEngine& rng,
    std::map<Element, std::size_t> const& counts,
    Shape const& shape,
    bool place_inside)
{
    const auto selected{ static_cast<std::size_t>(std::ranges::count_if(sites_, [&](auto const& site) {
        return place_inside == shape.contains(site.position());
    })) };
    auto remaining{ counts };
    std::size_t unassigned{ selected };
    for (auto const& [element, count] : counts)
    {
        if (count > unassigned)
            throw std::invalid_argument{ "Exact inventory exceeds the number of selected sites." };
        unassigned -= count;
    }
    remaining[Element::none] += unassigned;
    auto total{ selected };

    for (auto& site : sites_)
    {
        if (place_inside != shape.contains(site.position()))
            continue;
        auto draw{ rng.integer(total - 1) };
        for (auto& [element, count] : remaining)
        {
            if (draw < count)
            {
                site.set_element(*this, element);
                --count;
                --total;
                break;
            }
            draw -= count;
        }
    }
}

void Lattice::gradient_fill(
    simulation::RandomEngine& rng,
    Composition const& bottom,
    Displacement bottom_pos,
    Composition const& top,
    Displacement top_pos,
    std::function<double(double)> function,
    math::Axis axis)
{
    auto direction{ shape().vectors()[axis].normalized() };
    if (not (bottom_pos < top_pos))
        throw std::invalid_argument{ "Gradient requires increasing bounds." };

    for (auto& site : sites_)
    {
        auto distance{ direction.dot(site.position()).as<Displacement>() };

        if (distance < bottom_pos or distance >= top_pos)
            continue;

        const physics::Fraction fraction{ function(((distance - bottom_pos) / (top_pos - bottom_pos)).value()) };
        fraction.validate();
        site.set_element(*this, rng.element(Composition::interpolate(bottom, top, fraction)));
    }
}

math::Vector<3, Displacement> Lattice::displacement(Site const& from, Site const& to) const
{
    return geometry_.displacement(from.position(), to.position());
}

Site& Lattice::center_site()
{
    if (sites_.empty())
        throw std::logic_error{ "An empty lattice has no center site." };

    return *std::ranges::min_element(sites_, {}, [this](auto& site) {
        return (site.position() - shape().center()).norm_squared();
    });
}

std::size_t Lattice::number_atoms() const
{
    return std::ranges::count_if(sites_, &Site::is_occupied);
}

Fraction Lattice::solid_fraction() const
{
    if (sites_.empty())
        return 0.;
    return number_atoms() / static_cast<double>(sites_.size());
}

Fraction Lattice::fraction(Element element) const
{
    if (sites_.empty())
        return 0.;
    return std::ranges::count(sites_, element, &Site::element) / static_cast<double>(sites_.size());
}

std::size_t Lattice::broken_bonds() const
{
    return utility::sum(
        sites_ | std::views::filter(&Site::is_occupied) |
        std::views::transform(&Site::vacant_neighbors));
}

std::size_t Lattice::surface_atoms(Coordination vacancies) const
{
    auto is_surface{ [vacancies](
                         Site const& site) { return site.vacant_neighbors() >= vacancies; } };
    return std::ranges::distance(
        sites_ | std::views::filter(&Site::is_occupied) | std::views::filter(is_surface));
}

std::string Lattice::to_xyz_file(bool const bulk, std::size_t const precision) const
{
    if (precision < 1 or precision > std::numeric_limits<double>::max_digits10)
        throw std::invalid_argument{ "Invalid XYZ precision." };

    constexpr auto unit{ 0.1_nm };

    auto const& vectors{ shape().vectors() };
    auto const origin{ shape().center() - vectors.sum_columns() / 2 };

    auto const include = [bulk](Site const& site) {
        return site.is_occupied() and (bulk or site.is_surface());
    };
    auto const periodic = [this](math::Axis const axis) {
        return magic_enum::enum_flags_test(periodic_boundaries(), axis) ? 'T' : 'F';
    };

    auto const site_count{ std::ranges::count_if(sites_, include) };

    std::string text;
    text.reserve(256 + 64 * site_count);

    auto output{ std::back_inserter(text) };
    auto append_number = [&](std::floating_point auto const value) {
        std::format_to(output, "{:.{}g} ", value, precision);
    };

    std::format_to(output, "{}\nLattice=\"", site_count);

    for (auto const& vector : (vectors / unit).values())
        for (const double coordinate : vector)
            append_number(coordinate);

    std::format_to(output, "\" Origin=\"");

    for (const double coordinate : (origin / unit).values())
        append_number(coordinate);

    std::format_to(
        output,
        "\" Properties=species:S:1:pos:R:3 pbc=\"{} {} {}\"",
        periodic(math::Axis::x),
        periodic(math::Axis::y),
        periodic(math::Axis::z));

    if (not label_.empty())
        std::format_to(output, " Label={}", label_);

    text += '\n';

    for (auto const& site : sites_)
    {
        if (not include(site))
            continue;

        std::format_to(output, "{}\t", symbol(site.element()));

        for (const double coordinate : (site.position() / unit).values())
            append_number(coordinate);

        text += '\n';
    }

    return text;
}

std::format_context::iterator
std::formatter<Lattice>::format(Lattice const& lattice, std::format_context& context) const
{
    auto out{ context.out() };

    out = std::format_to(
        out,
        "\tUnit cell\n\t{:nm}\n\tshape {:nm}\n\n"
        "{} sites, {} atoms.\n"
        "Top surface miller indices {}.\n"
        "Periodic boundaries for {}-axes.\n"
        "Max path length {:nm}.\n",
        lattice.unit_cell(),
        lattice.shape(),
        lattice.sites().size(),
        lattice.number_atoms(),
        lattice.miller_indices(),
        magic_enum::enum_flags_name(lattice.periodic_boundaries()),
        lattice.neighbor_cutoff());

    out = std::format_to(out, "\nSite composition\n");

    for (auto& element : active_elements)
    {
        out = std::format_to(out, "{} {:%;.3}\n", element, lattice.fraction(element));
    }

    std::map<Coordination, std::size_t> distribution;

    for (auto const& site : lattice.sites())
        ++distribution[site.max_neighbors()];

    for (auto const& [neighbors, number] : distribution)
        out = std::format_to(out, "{} neighbors/site ({}x).\n", neighbors, number);

    out = std::format_to(
        out,
        "\nLattice Settings\n"
        "element_specific_neighbors = {}\n"
        "epsilon::distance = {:fm}\n"
        "epsilon::coordinate = {}\n",
        lattice::element_specific_neighbors,
        lattice::epsilon::distance,
        lattice::epsilon::coordinate);

    return out;
}

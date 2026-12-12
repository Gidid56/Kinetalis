#include "species.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <stdexcept>
#include <utility>

using namespace chemistry;
using namespace physics::unit::literals;

Species::Species(Atom atom)
    : Species{ std::string{ element::name(atom.element) }, {{ atom, {} }} }
{ }

Species::Species(std::string name, std::vector<Site> sites, std::vector<Bond> bonds)
    : name_{ std::move(name) }, sites_{ std::move(sites) }, bonds_{ std::move(bonds) }
{
    if (name_.empty() or sites_.empty())
        throw std::invalid_argument{ "A species requires a name and at least one atom." };

    for (auto const& site : sites_)
    {
        if (not element::is_valid(site.atom.element))
            throw std::invalid_argument{ "Invalid element in species." };
        for (std::size_t axis{}; axis < 3; ++axis)
            if (not std::isfinite(site.position[axis].value()))
                throw std::invalid_argument{ "Species coordinates must be finite." };
    }

    std::set<std::pair<std::size_t, std::size_t>> edges;
    for (auto& bond : bonds_)
    {
        if (bond.first >= sites_.size() or bond.second >= sites_.size() or bond.first == bond.second)
            throw std::invalid_argument{ "Invalid species bond endpoints." };
        if (bond.second < bond.first)
            std::swap(bond.first, bond.second);
        if (not edges.emplace(bond.first, bond.second).second)
            throw std::invalid_argument{ "Duplicate species bond." };
    }
}

std::string Species::formula() const
{
    std::map<std::string_view, std::size_t> counts;
    for (auto const& site : sites_)
        ++counts[element::symbol(site.atom.element)];

    std::string result;
    auto append = [&](std::string_view symbol, std::size_t count) {
        result += symbol;
        if (count > 1)
            result += std::to_string(count);
    };
    auto append_first = [&](std::string_view symbol) {
        if (auto const it{ counts.find(symbol) }; it != counts.end())
        {
            append(it->first, it->second);
            counts.erase(it);
        }
    };

    // Hill order: C, H, then alphabetical; alphabetical if carbon is absent.
    if (counts.contains("C"))
    {
        append_first("C");
        append_first("H");
    }
    for (auto const& [symbol, count] : counts)
        append(symbol, count);

    return result;
}

std::int64_t Species::charge() const noexcept
{
    std::int64_t total{};
    for (auto const& site : sites_)
        total += site.atom.charge;
    return total;
}

namespace
{
    // Rounded, representative gas-phase bond lengths for rigid structures.
    // See the NIST CCCBDB experimental geometry data:
    // https://cccbdb.nist.gov/geometries.asp
    Species diatomic(std::string name, Element first, Element second,
        physics::quantity::Displacement distance)
    {
        return Species{ std::move(name),
            {{ Atom{first}, {} }, { Atom{second}, { 0_pm, 0_pm, distance } }},
            {{ 0, 1 }} };
    }
}

Species species::H() { return Species{ Atom{Element::H} }; }
Species species::O() { return Species{ Atom{Element::O} }; }
Species species::H2() { return diatomic("Hydrogen", Element::H, Element::H, 74_pm); }
Species species::O2() { return diatomic("Oxygen", Element::O, Element::O, 121_pm); }
Species species::N2() { return diatomic("Nitrogen", Element::N, Element::N, 110_pm); }
Species species::CO() { return diatomic("Carbon monoxide", Element::C, Element::O, 113_pm); }
Species species::OH() { return diatomic("Hydroxyl", Element::O, Element::H, 97_pm); }

Species species::CO2()
{
    return Species{ "Carbon dioxide",
        {{ Atom{Element::C}, {} },
         { Atom{Element::O}, { 0_pm, 0_pm, -116_pm } },
         { Atom{Element::O}, { 0_pm, 0_pm, 116_pm } }},
        {{ 0, 1 }, { 0, 2 }} };
}

Species species::H2O()
{
    // O-H = approximately 96 pm, H-O-H = approximately 104.5 degrees.
    return Species{ "Water",
        {{ Atom{Element::O}, {} },
         { Atom{Element::H}, { 75.9_pm, 0_pm, 58.8_pm } },
         { Atom{Element::H}, { -75.9_pm, 0_pm, 58.8_pm } }},
        {{ 0, 1 }, { 0, 2 }} };
}

Species species::CH4()
{
    // Tetrahedron with C-H = approximately 109 pm.
    constexpr auto a{ 62.8_pm };
    return Species{ "Methane",
        {{ Atom{Element::C}, {} },
         { Atom{Element::H}, { a, a, a } },
         { Atom{Element::H}, { a, -a, -a } },
         { Atom{Element::H}, { -a, a, -a } },
         { Atom{Element::H}, { -a, -a, a } }},
        {{ 0, 1 }, { 0, 2 }, { 0, 3 }, { 0, 4 }} };
}

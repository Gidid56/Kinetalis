#pragma once
#include "lattice/unit_cell.h"
#include "chemistry/atom.h"
#include <utility>

namespace configuration::atomic
{
    struct BasisSite
    {
        lattice::Coordinate coordinate;
        chemistry::Atom atom;
    };

    // Populated basis; the geometric unit cell contains only coordinates.
    class UnitCell : public lattice::BasicUnitCell<BasisSite>
    {
        using Base = lattice::BasicUnitCell<BasisSite>;
        using Parameter = lattice::Parameter;
        using Bravais = lattice::Bravais;
        using Index = lattice::Index;

    public:
        using Base::Base;
        constexpr explicit UnitCell(Base cell) : Base{ std::move(cell) } {}

        template <Bravais bravais, class... Args>
        requires requires(Args&&... args) { Base::template conventional<bravais>(std::forward<Args>(args)...); }
        static constexpr UnitCell conventional(Args&&... args)
        {
            return UnitCell{ Base::template conventional<bravais>(std::forward<Args>(args)...) };
        }

        template <Bravais bravais>
        requires(lattice::system(bravais) == lattice::System::tetragonal or
                 lattice::system(bravais) == lattice::System::hexagonal)
        static constexpr UnitCell conventional(math::Vector<2, Parameter> const& parameters)
        {
            return UnitCell{ Base::template conventional<bravais>(parameters) };
        }

        template <Bravais bravais, class... Args>
        requires requires(Args&&... args) { Base::template primitive<bravais>(std::forward<Args>(args)...); }
        static constexpr UnitCell primitive(Args&&... args)
        {
            return UnitCell{ Base::template primitive<bravais>(std::forward<Args>(args)...) };
        }

        static constexpr UnitCell hcp(Parameter parameter)
        {
            return UnitCell{ Base::hcp(parameter) };
        }

        template <Bravais bravais>
        requires(lattice::system(bravais) == lattice::System::cubic)
        static constexpr UnitCell conventional(chemistry::Atom atom)
        {
            return conventional<bravais>(
                physics::Ratio{ lattice::parameters::smallest(lattice::centering(bravais)) } *
                2u * atom.display_radius()).fill(atom);
        }

        template <Bravais bravais>
        requires(lattice::system(bravais) == lattice::System::cubic)
        static constexpr UnitCell primitive(chemistry::Atom atom)
        {
            return primitive<bravais>(
                physics::Ratio{ lattice::parameters::smallest(lattice::centering(bravais)) } *
                2u * atom.display_radius()).fill(atom);
        }

        static constexpr UnitCell hcp(chemistry::Atom atom)
        {
            return hcp(2u * atom.display_radius()).fill(atom);
        }

        constexpr UnitCell& insert(Site site)
        {
            Base::insert(site);
            return *this;
        }

        constexpr UnitCell& fill(chemistry::Atom atom)
        {
            for (auto& site : *this)
                site.atom = atom;
            return *this;
        }

        constexpr UnitCell& set(Index index, chemistry::Atom atom)
        {
            if (index < size())
                begin()[index].atom = atom;
            return *this;
        }

        constexpr physics::Factor packing_fraction() const
        {
            return utility::sum(
                sites() | std::views::transform(&Site::atom) |
                std::views::transform(&chemistry::Atom::display_volume)) / volume();
        }

        constexpr lattice::UnitCell geometry() const
        {
            lattice::UnitCell::Sites basis;
            basis.reserve(size());
            for (auto const& site : sites())
                basis.push_back({ site.coordinate });
            lattice::UnitCell cell{ bravais(), vectors(), basis };
            cell.set_origin(center());
            return cell;
        }
    };
}

template <>
struct std::formatter<configuration::atomic::UnitCell> : std::formatter<lattice::Basis>
{
    std::format_context::iterator format(configuration::atomic::UnitCell const&, std::format_context&) const;
};

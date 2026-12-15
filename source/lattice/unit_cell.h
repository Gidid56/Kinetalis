#pragma once
#include <cmath>
#include <format>
#include <ranges>
#include <stdexcept>
#include "bravais.h"
#include "shapes.h"
#include <algorithm>
#include <functional>

#include <numeric>
#include <vector>

class lattice::UnitCell : public shape::Parallelepiped
{
public:
    using Sites = std::vector<Coordinate>;

private:
    Bravais bravais_;
    Sites sites_;

    constexpr UnitCell as_primitive() const
    {
        return {bravais_, vector::primitive_transform(centering(bravais_)).dot(vectors())};
    }

public:
    constexpr UnitCell(
        Bravais bravais,
        lattice::Basis const& vectors,
        Sites const& sites = { site::origin })
        : shape::Parallelepiped{ vectors },
          bravais_{ bravais },
          sites_{ sites }
    { }

    template <Bravais bravais>
    requires(lattice::system(bravais) == System::triclinic)
    static constexpr UnitCell conventional(Parameters const& parameters, Angles const& angles)
    {
        return { bravais,
            vector::conventional::triclinic(angles) * parameters,
            sites(centering(bravais)) };
    }

    template <Bravais bravais>
    requires(lattice::system(bravais) == System::monoclinic)
    static constexpr UnitCell conventional(Parameters const& parameters, Angle angle)
    {
        return { bravais,
            vector::conventional::monoclinic(angle) * parameters,
            sites(centering(bravais)) };
    }

    template <Bravais bravais>
    requires(lattice::system(bravais) == System::monoclinic)
    static constexpr UnitCell primitive(Parameters const& parameters, Angle angle)
    {
        return conventional<bravais>(parameters, angle).as_primitive();
    }

    template <Bravais bravais>
    requires(lattice::system(bravais) == System::orthorhombic)
    static constexpr UnitCell conventional(Parameters const& parameters)
    {
        return { bravais, CoordinateBasis::identity() * parameters, sites(centering(bravais)) };
    }

    template <Bravais bravais>
    requires(lattice::system(bravais) == System::orthorhombic)
    static constexpr UnitCell primitive(Parameters const& parameters)
    {
        return conventional<bravais>(parameters).as_primitive();
    }

    template <Bravais bravais>
    requires(lattice::system(bravais) == System::tetragonal)
    static constexpr UnitCell conventional(math::Vector<2, Parameter> const& parameters)
    {
        return { bravais,
            CoordinateBasis::identity() * Parameters{ parameters.x(), parameters.x(), parameters.y() },
            sites(centering(bravais)) };
    }

    template <Bravais bravais>
    requires(lattice::system(bravais) == System::tetragonal)
    static constexpr UnitCell primitive(math::Vector<2, Parameter> const& parameters)
    {
        return conventional<bravais>(parameters).as_primitive();
    }

    template <Bravais bravais>
    requires(lattice::system(bravais) == System::rhombohedral)
    static constexpr UnitCell conventional(Parameter parameter, Angle angle)
    {
        return { bravais,
            vector::conventional::rhombohedral(angle) * parameter,
            sites(centering(bravais)) };
    }

    template <Bravais bravais>
    requires(lattice::system(bravais) == System::hexagonal)
    static constexpr UnitCell conventional(math::Vector<2, Parameter> const& parameters)
    {
        return { bravais,
            vector::conventional::hexagonal * Parameters{ parameters.x(), parameters.x(), parameters.y() },
            sites(centering(bravais)) };
    }

    template <Bravais bravais>
    requires(lattice::system(bravais) == System::cubic)
    static constexpr UnitCell conventional(Parameter parameter)
    {
        return { bravais, CoordinateBasis::identity() * parameter, sites(centering(bravais)) };
    }

    template <Bravais bravais>
    requires(lattice::system(bravais) == System::cubic)
    static constexpr UnitCell primitive(Parameter parameter)
    {
        return conventional<bravais>(parameter).as_primitive();
    }

    static constexpr UnitCell hcp(Parameter parameter)
    {
        return { Bravais::hP,
            vector::conventional::hexagonal * lattice::parameter::hcp * parameter,
            Sites{ site::origin, site::hcp } };
    }

    static constexpr Sites sites(Centering centering)
    {
        using namespace site;

        switch (centering)
        {
            case Centering::none: return { origin };

            case Centering::base: return { origin, base };

            case Centering::body: return { origin, site::center };

            case Centering::face: return { origin, base, front, side };

            default: return {};
        }
    }

    constexpr UnitCell& insert(Coordinate coordinate)
    {
        sites_.push_back(coordinate);
        return *this;
    }

    constexpr ReciprocalVector miller_plane(MillerIndices const& miller_indices) const
    {
        return reciprocal_basis().transpose_dot(miller_indices);
    }

    constexpr shape::Parallelepiped oriented_periodic_supercell(
        MillerIndices const& orientation) const;

    constexpr Coordinate multiples_to_cover(Shape const& shape) const;

    // Requires a basis for which the nearest image lies in an adjacent cell.
    constexpr Distance nearest_neighbor_distance() const;

    constexpr auto metric() const { return vectors().dot(vectors().transposed()); }

    constexpr auto reciprocal_metric() const
    {
        return reciprocal_basis().dot(reciprocal_basis().transposed());
    }

    constexpr auto center_of_sites() const
    {
        return std::ranges::fold_left(sites_, Coordinate{}, std::plus{}) / std::size(sites_);
    }

    constexpr auto begin() { return sites_.begin(); }
    constexpr auto end() { return sites_.end(); }
    constexpr auto begin() const { return sites_.begin(); }
    constexpr auto end() const { return sites_.end(); }
    constexpr auto size() const { return sites_.size(); }
    constexpr shape::Parallelepiped shape() const { return *this; }
    constexpr auto bravais() const { return bravais_; }
    constexpr auto system() const { return lattice::system(bravais_); }
    constexpr auto& sites() const { return sites_; }

    constexpr bool operator==(UnitCell const& other) const
    {
        return bravais() == other.bravais() and center() == other.center() and
            vectors() == other.vectors() and sites() == other.sites();
    }
};

namespace lattice
{
    constexpr shape::Parallelepiped
    UnitCell::oriented_periodic_supercell(MillerIndices const& orientation) const
    {
        if (orientation.is_zero())
            throw std::invalid_argument{"Miller indices must not all be zero."};

        const auto divisor{std::gcd(std::gcd(std::abs(orientation.x()),
            std::abs(orientation.y())), std::abs(orientation.z()))};
        const MillerIndices direction{orientation / divisor};
        if (direction == MillerIndices::unit_z())
            return shape();

        if (system() != System::cubic or not is_cube())
            throw std::domain_error{
                "Nontrivial Miller supercells require an orthogonal cubic basis."};

        auto new_x{MillerIndices::unit_z().cross(direction)};
        if (new_x.is_zero())
            new_x = MillerIndices::unit_x();

        const auto new_y{direction.cross(new_x)};
        const math::Matrix<3, 3, int> transform{new_x, new_y, direction};
        return shape::Parallelepiped{transform.dot(vectors()), center()};
    }

    // Round the bounding box in reciprocal coordinates outward.
    constexpr Coordinate UnitCell::multiples_to_cover(Shape const& shape) const
    {
        auto outer_cuboid{ reciprocal_basis().transposed() * shape.outer_cuboid() };

        return ceil(abs(outer_cuboid)).sum_columns().values();
    }

    constexpr Distance UnitCell::nearest_neighbor_distance() const
    {
        if (sites_.empty())
            throw std::logic_error{ "Cannot determine the neighbor distance of an empty unit cell." };

        constexpr auto shifts{ Coordinate{ -1, 0, 1 }.cartesian_product() };
        // A translation by any primitive basis vector is a valid neighbor.
        auto min_distance{parameters().min()};

        for (auto& left : sites_)
            for (auto& right : sites_)
                for (auto const& shift : shifts)
                {
                    if (&left == &right and shift.is_zero())
                        continue;

                    const auto displacement{ vectors().transpose_dot(
                        right - left + shift) };
                    const auto distance{ displacement.norm() };

                    if (distance < min_distance)
                        min_distance = distance;
                }

        return min_distance;
    }
}

template <>
struct std::formatter<lattice::UnitCell> : public std::formatter<lattice::Basis>
{
    std::format_context::iterator format(lattice::UnitCell const& unitcell, std::format_context& context) const
    {
        auto out{ context.out() };
        out = std::format_to(out, "Bravais lattice = {}\nLattice vectors\n", magic_enum::enum_name(unitcell.bravais()));

        context.advance_to(out);
        out = std::formatter<lattice::Basis>::format(unitcell.vectors(), context);

        out = std::format_to(out, "\nBasis coordinates (fractional)\n");

        for (auto const& site : unitcell.sites())
            out = std::format_to(out, "{:5.3g}\n", site);

        out =
            std::format_to(out, "\nNearest-neighbor distance = {:nm}\n", unitcell.nearest_neighbor_distance());

        return out;
    }
};

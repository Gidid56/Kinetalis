#pragma once
#include <cmath>
#include <format>
#include <ranges>
#include <stdexcept>
#include "bravais.h"
#include "shape.h"
#include <algorithm>
#include <functional>

#include <numeric>
#include <optional>
#include <vector>

class lattice::UnitCell : public shape::Parallelepiped
{
public:
    using Sites = std::vector<Coordinate>;

private:
    Bravais bravais_;
    Sites sites_;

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
            vectors::conventional::triclinic(angles) * parameters,
            sites(centering(bravais)) };
    }

    template <Bravais bravais>
    requires(lattice::system(bravais) == System::monoclinic)
    static constexpr UnitCell conventional(Parameters const& parameters, Angle angle)
    {
        return { bravais,
            vectors::conventional::monoclinic(angle) * parameters,
            sites(centering(bravais)) };
    }

    template <Bravais bravais>
    requires(lattice::system(bravais) == System::monoclinic)
    static constexpr UnitCell primitive(Parameters const& parameters, Angle angle)
    {
        return { bravais,
            vectors::to::primitive(centering(bravais))
                    .dot(vectors::conventional::monoclinic(angle)) *
                parameters };
    }

    template <Bravais bravais>
    requires(lattice::system(bravais) == System::orthorhombic)
    static constexpr UnitCell conventional(Parameters const& parameters)
    {
        return { bravais, vectors::basis * parameters, sites(centering(bravais)) };
    }

    template <Bravais bravais>
    requires(lattice::system(bravais) == System::orthorhombic)
    static constexpr UnitCell primitive(Parameters const& parameters)
    {
        return { bravais,
            vectors::to::primitive(centering(bravais)).dot(vectors::basis * parameters) };
    }

    template <Bravais bravais>
    requires(lattice::system(bravais) == System::tetragonal)
    static constexpr UnitCell conventional(math::Vector<2, Parameter> const& p)
    {
        return { bravais,
            vectors::basis * Parameters{ p.x(), p.x(), p.y() },
            sites(centering(bravais)) };
    }

    template <Bravais bravais>
    requires(lattice::system(bravais) == System::tetragonal)
    static constexpr UnitCell primitive(math::Vector<2, Parameter> const& p)
    {
        return { bravais,
            vectors::to::primitive(centering(bravais))
                .dot(vectors::basis * Parameters{ p.x(), p.x(), p.y() }) };
    }

    template <Bravais bravais>
    requires(lattice::system(bravais) == System::rhombohedral)
    static constexpr UnitCell conventional(Parameter parameter, Angle angle)
    {
        return { bravais,
            vectors::conventional::rhombohedral(angle) * parameter,
            sites(centering(bravais)) };
    }

    template <Bravais bravais>
    requires(lattice::system(bravais) == System::hexagonal)
    static constexpr UnitCell conventional(math::Vector<2, Parameter> const& p)
    {
        return { bravais,
            vectors::conventional::hexagonal * Parameters{ p.x(), p.x(), p.y() },
            sites(centering(bravais)) };
    }

    template <Bravais bravais>
    requires(lattice::system(bravais) == System::cubic)
    static constexpr UnitCell conventional(Parameter parameter)
    {
        return { bravais, vectors::basis * parameter, sites(centering(bravais)) };
    }

    template <Bravais bravais>
    requires(lattice::system(bravais) == System::cubic)
    static constexpr UnitCell primitive(Parameter parameter)
    {
        return { bravais,
            vectors::to::primitive(centering(bravais)).dot(vectors::basis) * parameter };
    }

    static constexpr UnitCell hcp(Parameter parameter)
    {
        return { Bravais::hP,
            vectors::conventional::hexagonal * parameters::hcp * parameter,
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

    constexpr ReciprocalVector miller_plane(Indices const& miller_indices) const
    {
        return reciprocal_basis_.transpose_dot(miller_indices);
    }

    constexpr shape::Parallelepiped oriented_periodic_supercell(
        Indices const& new_z,
        Indices const& old_z = Indices::unit_z()) const;

    constexpr Coordinate multiples_to_cover(Shape const& shape) const;

    constexpr Distance nearest_neighbor_distance() const;

    constexpr auto metric() const { return vectors_.dot(vectors_.transposed()); }

    constexpr auto reciprocal_metric() const
    {
        return reciprocal_basis_.dot(reciprocal_basis_.transposed());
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
    constexpr std::size_t dynamic_memory_bytes() const noexcept
    {
        return sites_.capacity() * sizeof(Coordinate);
    }

    constexpr shape::Parallelepiped shape() const { return *this; }
    constexpr auto bravais() const { return bravais_; }
    constexpr auto system() const { return lattice::system(bravais_); }
    constexpr auto& sites() const { return sites_; }
};

namespace lattice
{
    constexpr shape::Parallelepiped
    UnitCell::oriented_periodic_supercell(Indices const& new_z, Indices const& old_z) const
    {
        if (new_z.is_zero())
            throw std::invalid_argument{ "Miller indices must not all be zero." };

        const auto divisor{
            std::gcd(std::gcd(std::abs(new_z.x()), std::abs(new_z.y())), std::abs(new_z.z()))
        };
        const Indices direction{ new_z / divisor };
        const Indices new_x{ old_z.cross(direction) };

        if (new_x.is_zero())
            return shape();

        if (system() != System::cubic)
            throw std::domain_error{
                "Rotated periodic Miller supercells currently require a cubic unit cell."
            };

        Indices new_y{ direction.cross(new_x) };
        math::Matrix<3, 3, int> new_vectors{ new_x, new_y, direction };

        // The lattice parameters are nonnegative magnitudes; the oriented basis
        // contains signed Cartesian displacements.
        return shape::Parallelepiped{ new_vectors * parameters() };
    }

    // Round the bounding box in reciprocal coordinates outward.
    constexpr Coordinate UnitCell::multiples_to_cover(Shape const& shape) const
    {
        auto outer_cuboid{ reciprocal_basis_.transposed() * shape.outer_cuboid() };

        return ceil(abs(outer_cuboid)).sum_columns().values();
    }

    constexpr Distance UnitCell::nearest_neighbor_distance() const
    {
        if (sites_.empty())
            throw std::logic_error{ "Cannot determine the neighbor distance of an empty unit cell." };

        constexpr auto shifts{ Coordinate{ -1, 0, 1 }.cartesian_product() };
        std::optional<Distance> min_distance;

        for (auto& left : sites_)
            for (auto& right : sites_)
                for (auto const& shift : shifts)
                {
                    if (&left == &right and shift.is_zero())
                        continue;

                    const auto displacement{ vectors_.transpose_dot(
                        right - left + shift) };
                    const auto distance{ displacement.norm() };

                    if (not min_distance or distance < *min_distance)
                        min_distance = distance;
                }

        if (not min_distance)
            throw std::logic_error{ "Cannot determine a neighbor distance." };

        return *min_distance;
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

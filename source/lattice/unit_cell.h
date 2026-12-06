#pragma once
#include "bravais.h"
#include "shape.h"
#include "chemistry/atom.h"
#include "utility/ranges.h"

#include <numeric>
#include <optional>
#include <vector>
// Crystal unit cell with fractional site coordinates and conventional or primitive
// constructors for supported Bravais lattices.
class lattice::UnitCell : public shape::Parallelepiped
{
public:
    struct Site
    {
        Coordinate coordinate;
        chemistry::Atom atom;
    };
    using Sites = std::vector<Site>;

private:
    Bravais bravais_;
    Sites sites_;

public:
    constexpr UnitCell(
        Bravais bravais,
        lattice::Basis const& vectors,
        Sites const& sites = { { site::origin } })
        : shape::Parallelepiped{ vectors },
          bravais_{ bravais },
          sites_{ sites }
    { }

    template <Bravais bravais>
    requires(system(bravais) == System::triclinic)
    static constexpr UnitCell conventional(Parameters const& parameters, Angles const& angles)
    {
        return { bravais,
            vectors::conventional::triclinic(angles) * parameters,
            sites(centering(bravais)) };
    }

    template <Bravais bravais>
    requires(system(bravais) == System::monoclinic)
    static constexpr UnitCell conventional(Parameters const& parameters, Angle angle)
    {
        return { bravais,
            vectors::conventional::monoclinic(angle) * parameters,
            sites(centering(bravais)) };
    }

    template <Bravais bravais>
    requires(system(bravais) == System::monoclinic)
    static constexpr UnitCell primitive(Parameters const& parameters, Angle angle)
    {
        return { bravais,
            vectors::to::primitive(centering(bravais))
                    .dot(vectors::conventional::monoclinic(angle)) *
                parameters };
    }

    template <Bravais bravais>
    requires(system(bravais) == System::orthorhombic)
    static constexpr UnitCell conventional(Parameters const& parameters)
    {
        return { bravais, vectors::basis * parameters, sites(centering(bravais)) };
    }

    template <Bravais bravais>
    requires(system(bravais) == System::orthorhombic)
    static constexpr UnitCell primitive(Parameters const& parameters)
    {
        return { bravais,
            vectors::to::primitive(centering(bravais)).dot(vectors::basis * parameters) };
    }

    template <Bravais bravais>
    requires(system(bravais) == System::tetragonal)
    static constexpr UnitCell conventional(math::Vector<2, Parameter> const& p)
    {
        return { bravais,
            vectors::basis * Parameters{ p.x(), p.x(), p.y() },
            sites(centering(bravais)) };
    }

    template <Bravais bravais>
    requires(system(bravais) == System::tetragonal)
    static constexpr UnitCell primitive(math::Vector<2, Parameter> const& p)
    {
        return { bravais,
            vectors::to::primitive(centering(bravais))
                .dot(vectors::basis * Parameters{ p.x(), p.x(), p.y() }) };
    }

    template <Bravais bravais>
    requires(system(bravais) == System::rhombohedral)
    static constexpr UnitCell conventional(Parameter parameter, Angle angle)
    {
        return { bravais,
            vectors::conventional::rhombohedral(angle) * parameter,
            sites(centering(bravais)) };
    }

    template <Bravais bravais>
    requires(system(bravais) == System::hexagonal)
    static constexpr UnitCell conventional(math::Vector<2, Parameter> const& p)
    {
        return { bravais,
            vectors::conventional::hexagonal * Parameters{ p.x(), p.x(), p.y() },
            sites(centering(bravais)) };
    }

    template <Bravais bravais>
    requires(system(bravais) == System::cubic)
    static constexpr UnitCell conventional(Parameter parameter)
    {
        return { bravais, vectors::basis * parameter, sites(centering(bravais)) };
    }

    template <Bravais bravais>
    requires(system(bravais) == System::cubic)
    static constexpr UnitCell primitive(Parameter parameter)
    {
        return { bravais,
            vectors::to::primitive(centering(bravais)).dot(vectors::basis) * parameter };
    }

    static constexpr UnitCell hcp(Parameter parameter)
    {
        return { Bravais::hP,
            vectors::conventional::hexagonal * parameters::hcp * parameter,
            Sites{ { site::origin }, { site::hcp } } };
    }

    template <Bravais bravais>
    requires(system(bravais) == System::cubic)
    static constexpr UnitCell conventional(chemistry::Atom atom)
    {
        return conventional<bravais>(
            (physics::Ratio{ parameters::smallest(centering(bravais)) } * 2_ratio * atom.display_radius()).template to<Parameter>())
            .fill(atom);
    }

    template <Bravais bravais>
    requires(system(bravais) == System::cubic)
    static constexpr UnitCell primitive(chemistry::Atom atom)
    {
        return primitive<bravais>(
            (physics::Ratio{ parameters::smallest(centering(bravais)) } * 2_ratio * atom.display_radius()).template to<Parameter>())
            .fill(atom);
    }

    static constexpr UnitCell hcp(chemistry::Atom atom)
    {
        return hcp((2_ratio * atom.display_radius()).to<Parameter>()).fill(atom);
    }

    static constexpr Sites sites(Centering centering)
    {
        using namespace site;

        switch (centering)
        {
            case Centering::none: return { { origin } };

            case Centering::base: return { { origin }, { base } };

            case Centering::body: return { { origin }, { site::center } };

            case Centering::face: return { { origin }, { base }, { front }, { side } };

            default: return {};
        }
    }

    constexpr UnitCell& insert(Site site)
    {
        sites_.emplace_back(site);
        return *this;
    }

    constexpr UnitCell& fill(chemistry::Atom atom)
    {
        for (auto& [site_, atom_] : sites_)
            atom_ = atom;
        return *this;
    }

    constexpr UnitCell& set(Index index, chemistry::Atom atom)
    {
        if (index < sites_.size())
            sites_[index].atom = atom;
        return *this;
    }

    constexpr ReciprocalVector miller_plane(Indices const& miller_indices) const
    {
        return reciprocal_basis_.transpose_dot(miller_indices);
    }

    constexpr shape::Parallelepiped oriented_periodic_supercell(
        Indices const& new_z,
        Indices const& old_z = Indices::unit_z()) const;

    // Calculates the minimum number of unit cell multiples
    // needed to fully cover a given shape.
    constexpr Coordinate multiples_to_cover(Shape const& shape) const;

    constexpr Distance next_neighbor_distance() const;

    constexpr auto metric() const { return vectors_.dot(vectors_.transposed()); }

    constexpr auto reciprocal_metric() const
    {
        return reciprocal_basis_.dot(reciprocal_basis_.transposed());
    }

    constexpr Factor packing_fraction() const
    {
        return utility::sum(
                   sites_ | std::views::transform(&Site::atom) |
                   std::views::transform(&chemistry::Atom::display_volume)) /
               this->volume();
    }

    constexpr auto center_of_sites() const
    {
        return utility::sum(sites_ | std::views::transform(&Site::coordinate)) / std::size(sites_);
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
};

namespace lattice
{
    /**
     * Return the parallelepiped shape of the unit cell when its x-y-plane is rotated to
     * be parallel to the miller plane defined by the given miller indices.
     * Calculation is analogous to a look-at matrix.
     * Works only for rectangular unit vectors (at least orthorombic crystal system),
     * because the unit vectors need to be parallel to reciprocal vectors (wave vectors)
     * 
     * @param newZ The miller indices of the plane that will become the new z-axis of the rotated
     *             parallelepiped.
     *
     * @throws std::runtime_error If the unit cell vectors are not rectangular.
     *
     * @returns A parallelepiped shape for the unit cell with the rotated x-y-plane.
     */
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
        return shape::Parallelepiped{ new_vectors * parameters().to<Displacement>() };
    }

    // The shape is first expanded into an outer cuboid using the shape's bounding box.
    // The outer cuboid is then transformed into reciprocal space by multiplying it
    // with the inverse of the wave vectors. Finally, the magnitudes
    // of the reciprocal space vectors are taken and rounded up to the nearest integer.
    // These integer values give the minimum number of unit cell multiples
    // in each reciprocal lattice direction that are required to fully cover the given shape.
    constexpr Coordinate UnitCell::multiples_to_cover(Shape const& shape) const
    {
        auto outer_cuboid{ reciprocal_basis_.transposed() * shape.outer_cuboid() };

        return ceil(abs(outer_cuboid)).sum_columns().to<physics::SignedNumber>();
    }

    constexpr Distance UnitCell::next_neighbor_distance() const
    {
        if (sites_.empty())
            throw std::logic_error{ "Cannot determine the neighbor distance of an empty unit cell." };

        constexpr auto shifts{ CoordinateDifference{ -1, 0, 1 }.cartesian_product() };
        std::optional<Distance> min_distance;

        for (auto& left : sites_)
            for (auto& right : sites_)
                for (auto const& shift : shifts)
                {
                    if (&left == &right and shift.is_zero())
                        continue;

                    const auto displacement{ vectors_.transpose_dot(
                        right.coordinate - left.coordinate + shift) };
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
    std::format_context::iterator format(lattice::UnitCell const&, std::format_context&) const;
};

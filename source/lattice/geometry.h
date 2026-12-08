#pragma once
#include "site.h"
#include "topology.h"
#include "unit_cell.h"
#include <stdexcept>

class lattice::Geometry
{
public:
    explicit Geometry(UnitCell const&, Indices miller_indices = { 0, 0, 1 });

    void construct_sites();
    void construct_neighbor_list();

    Site const& center_site() const;
    DisplacementVector displacement(Position const& from, Position const& to) const;
    DisplacementVector displacement(Index from, Index to) const
    {
        return displacement(position(from), position(to));
    }

    auto& scale_shape(math::Vector<3> const& scale)
    {
        if (sites_constructed_)
            throw std::logic_error{ "Cannot scale constructed geometry." };
        shape_.scale(scale);
        return *this;
    }
    auto& scale_shape(Parameters const& parameters)
    {
        if (sites_constructed_)
            throw std::logic_error{ "Cannot scale constructed geometry." };
        shape_.scale(parameters);
        return *this;
    }
    auto& set_periodic_boundaries(math::Axis axis)
    {
        if (topology_.constructed())
            throw std::logic_error{ "Cannot change constructed topology." };
        periodic_boundaries_ = axis;
        return *this;
    }
    auto& set_neighbor_cutoff(Distance distance)
    {
        if (topology_.constructed())
            throw std::logic_error{ "Cannot change constructed topology." };
        neighbor_cutoff_ = distance;
        return *this;
    }

    auto const& unit_cell() const noexcept { return unit_cell_; }
    auto const& miller_indices() const noexcept { return miller_indices_; }
    auto const& shape() const noexcept { return shape_; }
    auto periodic_boundaries() const noexcept { return periodic_boundaries_; }
    auto neighbor_cutoff() const noexcept { return neighbor_cutoff_; }

    auto const& sites() const noexcept { return sites_; }
    Position const& position(Index index) const { return sites_.at(index).position(); }
    auto const& topology() const noexcept { return topology_; }
    auto neighbors(Index index) const { return topology_.neighbors(index); }
    auto neighbor_count(Index index) const { return topology_.degree(index); }

private:
    void rotate_up();
    void sort_sites_by_hilbert();
    void make_periodic();

    UnitCell unit_cell_;
    Indices miller_indices_;
    shape::Parallelepiped shape_;
    Distance neighbor_cutoff_{};
    math::Axis periodic_boundaries_{};
    bool sites_constructed_{};
    Sites sites_;
    Topology topology_;
};

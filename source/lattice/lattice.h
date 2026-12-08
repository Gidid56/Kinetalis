#pragma once
#include <format>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include "shape.h"
#include "site.h"
#include "geometry.h"
#include "configuration/atomic/unit_cell.h"
#include <functional>
#include <map>
#include <cstddef>
// Transitional populated lattice for existing consumers.
// Geometric construction is delegated to Geometry; state moves to configuration next.
class lattice::Lattice
{
public:
    explicit Lattice(AtomicUnitCell const&, Indices miller_indices = { 0, 0, 1 });
    Lattice(Lattice const&) = default;
    Lattice(Lattice&&) = default;

    void construct_sites();
    void construct_neighbor_list();

    void fill(chemistry::Element);
    void fill(simulation::RandomEngine&, chemistry::Composition const&);
    void fill(chemistry::Element, Shape const&, bool place_inside = true);
    void fill(simulation::RandomEngine&, chemistry::Composition const&, Shape const&, bool place_inside = true);
    // Exact integer inventories; unassigned selected sites are vacant.
    void fill_exact(simulation::RandomEngine&, std::map<chemistry::Element, std::size_t> const&,
        Shape const&, bool place_inside = true);

    void set_fill_function(FillFunction&& function) { fill_function_ = std::move(function); }
    void apply_fill_function(simulation::RandomEngine& rng)
    {
        if (fill_function_)
            fill_function_(*this, rng);
    }
    void set_label(std::string const& label) { label_ = label; }

    void gradient_fill(
        simulation::RandomEngine&,
        chemistry::Composition const& bottom,
        Displacement,
        chemistry::Composition const& top,
        Displacement,
        std::function<double(double)> function = std::identity{},
        math::Axis axis = math::Axis::z);

    math::Vector<3, Displacement> displacement(Site const& from, Site const& to) const;

    auto& scale_shape(math::Vector<3> const& scale)
    {
        geometry_.scale_shape(scale);
        return *this;
    }
    auto& scale_shape(Parameters const& parameters)
    {
        geometry_.scale_shape(parameters);
        return *this;
    }
    auto& set_periodic_boundaries(math::Axis axis)
    {
        geometry_.set_periodic_boundaries(axis);
        return *this;
    }
    auto& set_neighbor_cutoff(Distance distance)
    {
        geometry_.set_neighbor_cutoff(distance);
        return *this;
    }

    Index site_index(Site const& site) const { return static_cast<Index>(&site - sites_.data()); }

    Site* neighbor(Index index) { return &sites_.at(neighbors().at(index)); }

    auto neighbors(this auto& self, Site const& site)
    {
        auto indices =
            std::span{ self.neighbors() }.subspan(site.neighbor_index(), site.max_neighbors());

        return indices | std::views::transform(
                             [sites = self.sites_.data()](Index index) { return sites + index; });
    }
    Site& center_site();

    std::size_t number_atoms() const;
    // Fractions are relative to all lattice sites, including vacancies.
    // An empty lattice retains the zero-fraction convention.
    physics::Fraction solid_fraction() const;
    physics::Fraction fraction(chemistry::Element) const;
    std::size_t broken_bonds() const;
    std::size_t surface_atoms(Coordination vacancies = 1) const;

    std::string to_xyz_file(bool const bulk, std::size_t const precision = 6) const;

    auto& unit_cell() const { return unit_cell_; }
    auto& miller_indices() const { return geometry_.miller_indices(); }
    auto& shape() const { return geometry_.shape(); }

    auto periodic_boundaries() const { return geometry_.periodic_boundaries(); }
    auto neighbor_cutoff() const { return geometry_.neighbor_cutoff(); }

    auto& sites() { return sites_; }
    auto& sites() const { return sites_; }
    auto const& neighbors() const { return geometry_.topology().indices(); }
    auto& fill_function() const { return fill_function_; }
    auto& master_alloy() const { return master_alloy_; }
    auto& label() const { return label_; }

private:
    AtomicUnitCell unit_cell_;
    Geometry geometry_;
    Sites sites_;

    lattice::FillFunction fill_function_;
    chemistry::Composition master_alloy_{};
    std::string label_{};
};

template <>
struct std::formatter<lattice::Lattice> : public std::formatter<std::string_view>
{
    std::format_context::iterator format(lattice::Lattice const&, std::format_context&) const;
};

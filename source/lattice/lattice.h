#pragma once
#include <format>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include "shape.h"
#include "site.h"
#include "unit_cell.h"
#include <functional>
#include <map>
#include <cstddef>
// Owns the lattice sites, neighbor indices and periodic simulation-cell geometry.
// Construct sites and neighbors before applying a fill function or starting KMC.
class lattice::Lattice
{
public:
    explicit Lattice(UnitCell const&, Indices miller_indices = { 0, 0, 1 });
    Lattice(Lattice const&) = default;
    Lattice(Lattice&&) = default;

    void construct_sites();
    void construct_neighbor_list();

private:
    void rotate_up();
    void sort_sites_by_hilbert();
    void make_periodic();

public:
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
        shape_.scale(scale);
        return *this;
    }
    auto& scale_shape(Parameters const& parameters)
    {
        shape_.scale(parameters);
        return *this;
    }
    auto& set_periodic_boundaries(math::Axis axis)
    {
        periodic_boundaries_ = axis;
        return *this;
    }
    auto& set_neighbor_cutoff(Distance distance)
    {
        neighbor_cutoff_ = distance;
        return *this;
    }

    Index site_index(Site const& site) const { return static_cast<Index>(&site - sites_.data()); }

    Site* neighbor(Index index) { return &sites_.at(neighbors_.at(index)); }

    auto neighbors(this auto& self, Site const& site)
    {
        auto indices =
            std::span{ self.neighbors_ }.subspan(site.neighbor_index(), site.max_neighbors());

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
    auto& miller_indices() const { return miller_indices_; }
    auto& shape() const { return shape_; }

    auto periodic_boundaries() const { return periodic_boundaries_; }
    auto neighbor_cutoff() const { return neighbor_cutoff_; }

    auto& sites() { return sites_; }
    auto& sites() const { return sites_; }
    auto& neighbors() const { return neighbors_; }
    auto& fill_function() const { return fill_function_; }
    auto& master_alloy() const { return master_alloy_; }
    auto& label() const { return label_; }

private:
    UnitCell unit_cell_;
    Indices miller_indices_;
    shape::Parallelepiped shape_;

    Distance neighbor_cutoff_{};
    math::Axis periodic_boundaries_{};

    Sites sites_;
    Neighbors neighbors_;

    lattice::FillFunction fill_function_;
    chemistry::Composition master_alloy_{};
    std::string label_{};
};

template <>
struct std::formatter<lattice::Lattice> : public std::formatter<std::string_view>
{
    std::format_context::iterator format(lattice::Lattice const&, std::format_context&) const;
};

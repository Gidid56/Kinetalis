#pragma once
#include "microstate/concepts.h"
#include "lattice/geometry.h"
#include "chemistry/composition.h"
#include "simulation/rng.h"
#include "environment.h"
#include "site.h"
#include "chemistry/atom.h"

#include <algorithm>
#include <cassert>
#include <limits>
#include <memory>
#include "physics/format.h"
#include <format>
#include <functional>
#include <map>
#include <ranges>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace microstate
{
    // Physical occupation and local environments, independent of KMC.
    template <class Environment_ = microstate::element::Coordination>
    class Elements
    {
    public:
        using Environment = Environment_;
        using Site = microstate::element::Site<Elements>;
        using Element = chemistry::Element;
        using Composition = chemistry::Composition;
        using Index = lattice::Index;
        using Count = microstate::element::Count;

        explicit Elements(lattice::SharedGeometry);
        explicit Elements(lattice::Specification);

        lattice::Geometry const& geometry() const noexcept { return *geometry_; }
        lattice::SharedGeometry const& shared_geometry() const noexcept { return geometry_; }

        std::size_t size() const noexcept { return states_.size(); }

        Site site(Index index) const
        {
            assert(index < size());
            return { *this, index };
        }

        auto sites() const
        {
            return lattice::site_indices(size()) |
                std::views::transform([this](Index index) {
                    return Site{ *this, index };
                });
        }

        auto neighbors(Index index) const
        {
            return geometry().neighbors(index) | std::views::transform([this](Index neighbor) {
                return Site{ *this, neighbor };
            });
        }

        auto neighbors(Site const& site) const { return neighbors(site.index()); }
        auto center_site() const { return site(geometry().center_site().index()); }

        Element element(Index index) const { assert(index < size()); return states_[index].element; }
        Element occupation(Index index) const { return element(index); }
        Count coordination(Index index) const { assert(index < size()); return states_[index].environment.occupied(); }

        Count coordination(Index index, Element element) const
        {
            assert(index < size());
            auto const& environment{ states_[index].environment };
            if (element == Element::none)
                return static_cast<Count>(geometry().neighbor_count(index) - environment.occupied());

            if (auto const count{ environment.cached_count(element) })
                return *count;

            // Uncached species remain valid occupations.
            return static_cast<Count>(std::ranges::count_if(geometry().neighbors(index),
                [&](Index neighbor) { return states_[neighbor].element == element; }));
        }

        void set_element(Index index, Element element)
        {
            assert(index < size());
            auto& state{ states_[index] };
            if (state.element != element)
                replace_element(state, element, geometry().neighbors(index));
        }

        // The neighborhood must belong to this microstate's immutable geometry.
        void set_element(lattice::Neighborhood neighbors, Element element)
        {
            assert(neighbors.index() < size());
            auto& state{ states_[neighbors.index()] };
            if (state.element != element)
                replace_element(state, element, neighbors);
        }

        void exchange(Index first, Index second)
        {
            const auto previous{ element(first) }, next{ element(second) };
            if (previous == next)
                return;
            set_element(first, next);
            set_element(second, previous);
        }

        void exchange(lattice::Neighborhood first, lattice::Neighborhood second)
        {
            const auto previous{ element(first.index()) }, next{ element(second.index()) };
            if (previous == next)
                return;
            set_element(first, next);
            set_element(second, previous);
        }

        void set_occupation(Index index, Element element) { set_element(index, element); }
        void set_occupation(lattice::Neighborhood neighbors, Element element) { set_element(neighbors, element); }

        void fill(Element);
        void fill(simulation::RNG&, Composition const&);
        void fill(Element, lattice::Shape const&, bool place_inside = true);
        void fill(simulation::RNG&, Composition const&, lattice::Shape const&,
            bool place_inside = true);
        void fill_exact(simulation::RNG&, std::map<Element, std::size_t> const&,
            lattice::Shape const&, bool place_inside = true);
        void fill_basis(std::span<Element const>);
        void gradient_fill(simulation::RNG&, Composition const& bottom,
            lattice::Displacement, Composition const& top, lattice::Displacement,
            std::function<double(double)> function = std::identity{}, math::Axis axis = math::Axis::z);

        std::size_t number_atoms() const;
        physics::Fraction solid_fraction() const;
        physics::Fraction fraction(Element) const;
        std::size_t broken_bonds() const;
        std::size_t surface_atoms(std::size_t vacancies = 1) const;
        // Extended XYZ in angstroms; IDs identify lattice sites, not moving atoms.
        std::string to_xyz_file(bool bulk, std::size_t precision = 6) const;

        auto const& label() const noexcept { return label_; }
        void set_label(std::string label) { label_ = std::move(label); }

    private:
        friend class microstate::element::Site<Elements>;

        struct State
        {
            Element element{};
            Environment environment{};
        };

        void replace_element(State& state, Element element, lattice::Neighborhood neighbors)
        {
            for (auto neighbor : neighbors)
                states_[neighbor].environment.update(state.element, element);
            state.element = element;
        }

        lattice::SharedGeometry geometry_;
        std::vector<State> states_;
        std::string label_;
    };
}

namespace microstate::element
{
    // Serialization is shared by all environment representations.
    using ReadSite = std::function<std::pair<chemistry::Element, Count>(lattice::Index)>;
    std::string to_xyz(lattice::Geometry const&, std::string_view label,
        bool bulk, std::size_t precision, ReadSite const&);
    std::format_context::iterator format_state(std::map<chemistry::Element, std::size_t> const&,
        std::size_t size, std::string_view label, std::format_context&);
}

namespace microstate
{
    template <class Environment_>
    Elements<Environment_>::Elements(lattice::SharedGeometry geometry)
        : geometry_{ std::move(geometry) }
    {
        if (not geometry_)
            throw std::invalid_argument{ "Element microstate requires a geometry." };

        if (geometry_->topology().maximum_degree() > std::numeric_limits<Count>::max())
            throw std::overflow_error{"Coordination exceeds storage width."};

        states_.resize(geometry_->size());
    }

    template <class Environment_>
    Elements<Environment_>::Elements(lattice::Specification specification)
        : Elements{ std::make_shared<lattice::Geometry const>(std::move(specification)) } {}

    template <class Environment_>
    void Elements<Environment_>::fill(Element element)
    {
        for (auto site : sites())
            set_element(site.index(), element);
    }

    template <class Environment_>
    void Elements<Environment_>::fill(simulation::RNG& rng, Composition const& composition)
    {
        for (auto site : sites())
            set_element(site.index(), rng.element(composition));
    }

    template <class Environment_>
    void Elements<Environment_>::fill(Element element, lattice::Shape const& shape, bool place_inside)
    {
        for (auto site : sites())
        {
            if (place_inside == shape.contains(site.position()))
            {
                set_element(site.index(), element);
            }
        }
    }

    template <class Environment_>
    void Elements<Environment_>::fill(
        simulation::RNG& rng,
        Composition const& composition,
        lattice::Shape const& shape,
        bool place_inside)
    {
        for (auto site : sites())
        {
            if (place_inside == shape.contains(site.position()))
            {
                set_element(site.index(), rng.element(composition));
            }
        }
    }

    template <class Environment_>
    void Elements<Environment_>::fill_exact(
        simulation::RNG& rng,
        std::map<Element, std::size_t> const& counts,
        lattice::Shape const& shape,
        bool place_inside)
    {
        const auto selected{ static_cast<std::size_t>(std::ranges::count_if(sites(), [&](auto const& site) {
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

        for (auto site : sites())
        {
            if (place_inside != shape.contains(site.position()))
                continue;
            auto draw{ rng.integer(total - 1) };
            for (auto& [element, count] : remaining)
            {
                if (draw < count)
                {
                    set_element(site.index(), element);
                    --count;
                    --total;
                    break;
                }
                draw -= count;
            }
        }
    }

    template <class Environment_>
    void Elements<Environment_>::gradient_fill(
        simulation::RNG& rng,
        Composition const& bottom,
        lattice::Displacement bottom_pos,
        Composition const& top,
        lattice::Displacement top_pos,
        std::function<double(double)> function,
        math::Axis axis)
    {
        auto direction{ geometry().shape().vectors()[axis].normalized() };
        if (not (bottom_pos < top_pos))
            throw std::invalid_argument{ "Gradient requires increasing bounds." };

        for (auto site : sites())
        {
            auto distance{ direction.dot(site.position()).template as<lattice::Displacement>() };

            if (distance < bottom_pos or distance >= top_pos)
                continue;

            const physics::Fraction fraction{ function(((distance - bottom_pos) / (top_pos - bottom_pos)).value()) };
            fraction.validate();
            set_element(site.index(), rng.element(Composition::interpolate(bottom, top, fraction)));
        }
    }

    template <class Environment_>
    void Elements<Environment_>::fill_basis(std::span<Element const> basis)
    {
        if (basis.size() != geometry().unit_cell().size())
            throw std::invalid_argument{ "Element basis size does not match geometry." };

        for (auto site : sites())
            set_element(site.index(), basis[site.basis_index()]);
    }

    template <class Environment_>
    std::size_t Elements<Environment_>::number_atoms() const
    {
        return std::ranges::count_if(sites(), &Site::is_occupied);
    }

    template <class Environment_>
    physics::Fraction Elements<Environment_>::solid_fraction() const
    {
        if (size() == 0)
            return 0.;
        return number_atoms() / static_cast<double>(size());
    }

    template <class Environment_>
    physics::Fraction Elements<Environment_>::fraction(Element element) const
    {
        if (size() == 0)
            return 0.;
        return std::ranges::count(sites(), element, &Site::element) / static_cast<double>(size());
    }

    template <class Environment_>
    std::size_t Elements<Environment_>::broken_bonds() const
    {
        return std::ranges::fold_left(
            sites() | std::views::filter(&Site::is_occupied) |
            std::views::transform(&Site::vacant_neighbors),
            std::size_t{}, std::plus{});
    }

    template <class Environment_>
    std::size_t Elements<Environment_>::surface_atoms(std::size_t vacancies) const
    {
        auto is_surface{ [vacancies](
                             Site const& site) { return site.vacant_neighbors() >= vacancies; } };
        return std::ranges::distance(
            sites() | std::views::filter(&Site::is_occupied) | std::views::filter(is_surface));
    }

    template <class Environment_>
    std::string Elements<Environment_>::to_xyz_file(bool bulk, std::size_t precision) const
    {
        return microstate::element::to_xyz(geometry(), label_, bulk, precision, [this](Index index) {
            return std::pair{ element(index), coordination(index) };
        });
    }
}

template <class Environment_>
struct std::formatter<microstate::Elements<Environment_>> : std::formatter<std::string_view>
{
    std::format_context::iterator format(
        microstate::Elements<Environment_> const& state, std::format_context& context) const
    {
        std::map<chemistry::Element, std::size_t> populations;
        for (auto site : state.sites())
            ++populations[site.element()];
        return microstate::element::format_state(populations, state.size(), state.label(), context);
    }
};

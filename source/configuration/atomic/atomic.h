#pragma once
#include "configuration/concepts.h"
#include "lattice/geometry.h"
#include "chemistry/composition.h"
#include "simulation/random_engine.h"
#include "environment.h"
#include "site.h"
#include "unit_cell.h"

#include <algorithm>
#include <format>
#include <functional>
#include <limits>
#include <map>
#include <ranges>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace configuration
{
    // Physical occupation and local environments, independent of KMC.
    template <class EnvironmentT = atomic::Coordination>
    class Atomic
    {
    public:
        using Environment = EnvironmentT;
        using Site = atomic::SiteView<Atomic>;
        using Element = chemistry::Element;
        using Composition = chemistry::Composition;
        using Index = lattice::Index;
        using Count = atomic::Count;

        explicit Atomic(lattice::SharedGeometry geometry)
            : geometry_{ std::move(geometry) }
        {
            if (not geometry_ or not geometry_->topology().constructed() or
                geometry_->topology().size() != geometry_->sites().size())
                throw std::invalid_argument{ "Atomic configuration requires constructed geometry and topology." };

            for (auto const& site : geometry_->sites())
                if (geometry_->neighbor_count(site.index()) > std::numeric_limits<Count>::max())
                    throw std::overflow_error{ "Increase atomic::Count size." };

            states_.resize(geometry_->sites().size());
        }

        explicit Atomic(lattice::Geometry geometry)
            : Atomic{ std::make_shared<lattice::Geometry const>(std::move(geometry)) } {}

        lattice::Geometry const& geometry() const noexcept { return *geometry_; }
        lattice::SharedGeometry const& shared_geometry() const noexcept { return geometry_; }

        std::size_t size() const noexcept { return states_.size(); }
        Site site(Index index) const
        {
            if (index >= size())
                throw std::out_of_range{ "Invalid configuration site index." };
            return { *this, index };
        }

        auto sites() const
        {
            return geometry().sites() | std::views::transform([this](auto const& site) {
                return Site{ *this, site.index() };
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

        Element element(Index index) const { return states_.at(index).element; }
        Count coordination(Index index) const { return states_.at(index).environment.occupied; }

        Count coordination(Index index, Element element) const
        {
            auto const& environment{ states_.at(index).environment };
            if (element == Element::none)
                return static_cast<Count>(geometry().neighbor_count(index) - environment.occupied);

            if constexpr (requires { environment.cached_count(element); })
                if (auto const count{ environment.cached_count(element) })
                    return *count;

            // Uncached species remain valid occupations.
            return static_cast<Count>(std::ranges::count_if(geometry().neighbors(index),
                [&](Index neighbor) { return states_[neighbor].element == element; }));
        }

        bool is_pristine(Index index) const { return states_.at(index).pristine; }

        void set_element(Index index, Element element)
        {
            auto& state{ states_.at(index) };
            if (state.element == element)
                return;

            for (auto neighbor : geometry().neighbors(index))
                states_[neighbor].environment.update(state.element, element);

            state.element = element;
            state.pristine = false;
        }

        void exchange(Index first, Index second)
        {
            auto const a{ element(first) }, b{ element(second) };
            set_element(first, b);
            set_element(second, a);
        }

        void set_pristine(Index index, bool enabled) { states_.at(index).pristine = enabled; }
        void mark_pristine()
        {
            for (auto& state : states_)
                state.pristine = true;
        }

        void fill(Element);
        void fill(simulation::RandomEngine&, Composition const&);
        void fill(Element, lattice::Shape const&, bool place_inside = true);
        void fill(simulation::RandomEngine&, Composition const&, lattice::Shape const&,
            bool place_inside = true);
        void fill_exact(simulation::RandomEngine&, std::map<Element, std::size_t> const&,
            lattice::Shape const&, bool place_inside = true);
        void fill_basis(atomic::UnitCell const&);
        void gradient_fill(simulation::RandomEngine&, Composition const& bottom,
            lattice::Displacement, Composition const& top, lattice::Displacement,
            std::function<double(double)> function = std::identity{}, math::Axis axis = math::Axis::z);

        std::size_t number_atoms() const;
        physics::Fraction solid_fraction() const;
        physics::Fraction fraction(Element) const;
        std::size_t broken_bonds() const;
        std::size_t surface_atoms(std::size_t vacancies = 1) const;
        std::string to_xyz_file(bool bulk, std::size_t precision = 6) const;

        auto const& master_alloy() const noexcept { return master_alloy_; }
        auto const& label() const noexcept { return label_; }
        void set_label(std::string label) { label_ = std::move(label); }

    private:
        friend class atomic::SiteView<Atomic>;

        struct State
        {
            Element element{};
            Environment environment{};
            bool pristine{};
        };

        lattice::SharedGeometry geometry_;
        std::vector<State> states_;
        Composition master_alloy_;
        std::string label_;
    };
}

#include "atomic_impl.hpp"

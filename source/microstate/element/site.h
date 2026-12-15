#pragma once
#include "lattice/types.h"
#include "environment.h"
#include "microstate/occupation.h"

namespace microstate::element
{
    // Non-owning, read-only access to a physical site and its geometry.
    template <class Microstate_>
    class Site
    {
    public:
        auto index() const noexcept { return index_; }
        lattice::Position const& position() const { return microstate_->geometry().position(index_); }
        auto basis_index() const { return microstate_->geometry().basis_index(index_); }

        auto element() const noexcept { return microstate_->states_[index_].element; }
        auto occupation() const noexcept { return element(); }
        auto coordination() const noexcept { return microstate_->states_[index_].environment.occupied(); }
        auto coordination(Element element) const { return microstate_->coordination(index_, element); }
        auto neighbors() const { return microstate_->geometry().neighbors(index_); }
        auto max_neighbors() const { return microstate_->geometry().neighbor_count(index_); }
        auto vacant_neighbors() const { return max_neighbors() - coordination(); }

        static_assert(microstate::vacancy<Element> == Element::none);
        bool is_occupied() const { return occupation() != microstate::vacancy<Element>; }
        bool is_vacant() const { return not is_occupied(); }
        bool is_surface() const { return coordination() != max_neighbors(); }
        bool is_bulk() const { return not is_surface(); }

    private:
        friend Microstate_;

        // Only the microstate constructs views, from already valid indices.
        Site(Microstate_ const& microstate, lattice::Index index)
            : microstate_{ &microstate }, index_{ index } {}

        Microstate_ const* microstate_;
        lattice::Index index_;
    };
}

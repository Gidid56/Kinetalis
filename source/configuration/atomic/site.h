#pragma once
#include "lattice/types.h"
#include "environment.h"

namespace configuration::atomic
{
    // Non-owning, read-only access to a physical site and its geometry.
    template <class ConfigurationT>
    class SiteView
    {
    public:
        auto index() const noexcept { return index_; }
        auto const& position() const { return configuration_->geometry().position(index_); }
        auto basis_index() const { return configuration_->geometry().sites()[index_].basis_index(); }

        auto element() const noexcept { return configuration_->states_[index_].element; }
        auto coordination() const noexcept { return configuration_->states_[index_].environment.occupied; }
        auto coordination(Element element) const { return configuration_->coordination(index_, element); }
        auto max_neighbors() const { return configuration_->geometry().neighbor_count(index_); }
        auto vacant_neighbors() const { return max_neighbors() - coordination(); }

        bool is_occupied() const { return element() != Element::none; }
        bool is_vacant() const { return not is_occupied(); }
        bool is_surface() const { return coordination() != max_neighbors(); }
        bool is_bulk() const { return not is_surface(); }
        bool is_pristine() const noexcept { return configuration_->states_[index_].pristine; }

    private:
        friend ConfigurationT;

        // Only the configuration constructs views, from already valid indices.
        SiteView(ConfigurationT const& configuration, lattice::Index index)
            : configuration_{ &configuration }, index_{ index } {}

        ConfigurationT const* configuration_;
        lattice::Index index_;
    };
}

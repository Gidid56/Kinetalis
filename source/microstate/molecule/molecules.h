#pragma once
#include "lattice/geometry.h"
#include "microstate/concepts.h"
#include "site.h"

#include <cstddef>
#include <cassert>
#include <format>
#include <ranges>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace microstate
{
    // One rigid atomic or molecular species per adsorption site.
    // The species table and lattice geometry are immutable and shareable.
    class Molecules
    {
    public:
        using Index = lattice::Index;
        using Site = molecule::Site;
        using SpeciesId = molecule::SpeciesId;
        using SpeciesTable = molecule::SpeciesTable;
        using SharedSpecies = molecule::SharedSpecies;

        explicit Molecules(lattice::SharedGeometry, SharedSpecies);
        explicit Molecules(lattice::Specification, SharedSpecies);

        lattice::Geometry const& geometry() const noexcept { return *geometry_; }
        lattice::SharedGeometry const& shared_geometry() const noexcept { return geometry_; }
        SpeciesTable const& species_table() const noexcept { return *species_; }
        std::string species_name(SpeciesId id) const { return species_->definition(id).formula(); }
        SharedSpecies const& shared_species() const noexcept { return species_; }

        std::size_t size() const noexcept { return occupations_.size(); }
        SpeciesId species(Index index) const { assert(index < size()); return occupations_[index]; }
        SpeciesId occupation(Index index) const { return species(index); }
        std::span<SpeciesId const> occupations() const noexcept { return occupations_; }

        Site site(Index index) const
        {
            assert(index < size());
            return { *this, index };
        }

        auto sites() const
        {
            return lattice::site_indices(size()) |
                std::views::transform([this](Index index) { return Site{ *this, index }; });
        }

        auto neighbors(Index index) const
        {
            return geometry().neighbors(index) |
                std::views::transform([this](Index neighbor) { return Site{ *this, neighbor }; });
        }

        auto neighbors(Site const& site) const { return neighbors(site.index()); }
        auto center_site() const { return site(geometry().center_site().index()); }

        void set_species(Index index, SpeciesId id)
        {
            validate_species(id);
            assert(index < size());
            occupations_[index] = id;
        }

        void set_species(lattice::Neighborhood neighbors, SpeciesId id)
        {
            set_species(neighbors.index(), id);
        }

        void set_occupation(Index index, SpeciesId id) { set_species(index, id); }
        void set_occupation(lattice::Neighborhood neighbors, SpeciesId id) { set_species(neighbors, id); }

        void exchange(Index first, Index second)
        {
            assert(first < size() and second < size());
            std::swap(occupations_[first], occupations_[second]);
        }

        void exchange(lattice::Neighborhood first, lattice::Neighborhood second)
        {
            exchange(first.index(), second.index());
        }

        void fill(SpeciesId);
        std::size_t count(SpeciesId) const;
        physics::Fraction fraction(SpeciesId) const;
        physics::Fraction occupied_fraction() const;

        std::string to_xyz_file(std::size_t precision = 6) const;

        auto const& label() const noexcept { return label_; }
        void set_label(std::string label) { label_ = std::move(label); }

    private:
        friend class molecule::Site;
        void validate_species(SpeciesId id) const
        {
            if (id != molecule::vacant and not species_->contains(id))
                throw std::out_of_range{"Invalid molecular species ID."};
        }

        lattice::SharedGeometry geometry_;
        SharedSpecies species_;
        std::vector<SpeciesId> occupations_;
        std::string label_;
    };

    inline lattice::Position const& molecule::Site::position() const { return state_->geometry().position(index_); }
    inline lattice::Index molecule::Site::basis_index() const { return state_->geometry().basis_index(index_); }
    inline lattice::Neighborhood molecule::Site::neighbors() const { return state_->geometry().neighbors(index_); }
    inline std::size_t molecule::Site::max_neighbors() const { return state_->geometry().neighbor_count(index_); }
    inline molecule::SpeciesId molecule::Site::species() const noexcept { return state_->occupations_[index_]; }
}

template <>
struct std::formatter<microstate::Molecules> : std::formatter<std::string_view>
{
    std::format_context::iterator format(microstate::Molecules const&, std::format_context&) const;
};

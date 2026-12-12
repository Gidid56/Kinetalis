#pragma once
#include "lattice/geometry.h"
#include "microstate/concepts.h"
#include "site.h"

#include <cstddef>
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
        SharedSpecies const& shared_species() const noexcept { return species_; }

        std::size_t size() const noexcept { return occupations_.size(); }
        SpeciesId species(Index index) const { return occupations_.at(index); }
        std::span<SpeciesId const> occupations() const noexcept { return occupations_; }

        Site site(Index index) const
        {
            if (index >= size())
                throw std::out_of_range{ "Invalid molecular site index." };
            return { *this, index };
        }

        auto sites() const
        {
            return std::views::iota(Index{}, static_cast<Index>(size())) |
                std::views::transform([this](Index index) { return Site{ *this, index }; });
        }

        auto neighbors(Index index) const
        {
            return geometry().neighbors(index) |
                std::views::transform([this](Index neighbor) { return Site{ *this, neighbor }; });
        }

        auto neighbors(Site const& site) const { return neighbors(site.index()); }
        auto center_site() const { return site(geometry().center_site().index()); }

        void set_species(Index, SpeciesId);
        void exchange(Index, Index);
        void fill(SpeciesId);
        std::size_t count(SpeciesId) const;
        physics::Fraction fraction(SpeciesId) const;
        physics::Fraction occupied_fraction() const;

        std::string to_xyz_file(std::size_t precision = 6) const;

        auto const& label() const noexcept { return label_; }
        void set_label(std::string label) { label_ = std::move(label); }

    private:
        friend class molecule::Site;
        void validate_species(SpeciesId) const;

        lattice::SharedGeometry geometry_;
        SharedSpecies species_;
        std::vector<SpeciesId> occupations_;
        std::string label_;
    };
}

template <>
struct std::formatter<microstate::Molecules> : std::formatter<std::string_view>
{
    std::format_context::iterator format(microstate::Molecules const&, std::format_context&) const;
};

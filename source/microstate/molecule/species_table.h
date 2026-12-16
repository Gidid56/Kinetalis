#pragma once
#include "chemistry/species.h"
#include "microstate/occupation.h"

#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

namespace microstate::molecule
{
    using SpeciesId = std::uint16_t;
    inline constexpr auto vacant{ microstate::vacancy<SpeciesId> };
    inline constexpr std::size_t max_species{ std::numeric_limits<SpeciesId>::max() };

    // IDs are local to this table: zero is vacancy, definitions are one-based.
    class SpeciesTable
    {
    public:
        explicit SpeciesTable(std::vector<chemistry::Species> definitions)
            : definitions_{std::move(definitions)}
        {
            if (definitions_.size() > max_species)
                throw std::length_error{"Too many molecular species."};
        }

        std::size_t size() const noexcept { return definitions_.size(); }
        bool contains(SpeciesId id) const noexcept { return id != vacant and id <= size(); }
        std::span<chemistry::Species const> definitions() const noexcept { return definitions_; }

        chemistry::Species const& definition(SpeciesId id) const
        {
            if (not contains(id))
                throw std::out_of_range{ "Invalid molecular species ID." };
            return definitions_[id - 1];
        }

    private:
        const std::vector<chemistry::Species> definitions_;
    };

    using SharedSpecies = std::shared_ptr<SpeciesTable const>;
}

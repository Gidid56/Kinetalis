#pragma once
#include "microstate/molecule/species_table.h"

#include <algorithm>
#include <cstddef>
#include <stdexcept>

namespace viewer::molecular
{
    inline std::size_t atom_slots(microstate::molecule::SpeciesTable const& table)
    {
        std::size_t result{1};
        for (auto const& species : table.definitions())
            result = std::max(result, species.sites().size());
        return result;
    }

    inline std::size_t sphere_count(std::size_t sites, std::size_t slots, std::size_t limit)
    {
        if (slots == 0 or sites > limit / slots)
            throw std::length_error{"Too many molecular atom slots for one GPU mesh."};
        return sites * slots;
    }
}

#pragma once
#include "lattice/types.h"
#include "species_table.h"

namespace microstate
{
    class Molecules;

    namespace molecule
    {
        class Site
        {
        public:
            lattice::Index index() const noexcept { return index_; }
            lattice::Position const& position() const;
            lattice::Index basis_index() const;
            lattice::Neighborhood neighbors() const;
            std::size_t max_neighbors() const;
            SpeciesId species() const noexcept;
            SpeciesId occupation() const noexcept { return species(); }
            bool is_occupied() const noexcept { return species() != vacant; }
            bool is_vacant() const noexcept { return not is_occupied(); }

        private:
            friend class microstate::Molecules;
            Site(Molecules const& state, lattice::Index index) noexcept
                : state_{ &state }, index_{ index } {}

            Molecules const* state_;
            lattice::Index index_;
        };
    }
}

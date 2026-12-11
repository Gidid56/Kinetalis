#pragma once
#include "microstate/atomic/atomic.h"
#include "utility/enums.h"

#include <algorithm>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

namespace microstate::atomic::measurements
{
    template <microstate::IsAtomicMicrostate C>
    class Surface
    {
    public:
        void initialize(C const& crystal)
        {
            sites_ = crystal.surface_atoms();
            bonds_ = crystal.broken_bonds();
        }

        auto sites() const noexcept { return sites_; }
        auto bonds() const noexcept { return bonds_; }

        void remove(C const& crystal, std::span<lattice::Index const> locations)
        {
            update(crystal, locations, false);
        }

        void add(C const& crystal, std::span<lattice::Index const> locations)
        {
            update(crystal, locations, true);
        }

    private:
        // Account for removal from the initial state and insertion into the
        // final state separately. Both use an empty event location as reference.
        void update(C const& crystal, std::span<lattice::Index const> locations, bool add)
        {
            if (std::ranges::count_if(locations, [&](auto index) {
                    return crystal.site(index).is_occupied();
                }) > 1)
                throw std::logic_error{ "Surface requires at most one occupied event site." };

            for (auto index : locations)
            {
                auto const site{ crystal.site(index) };
                if (not site.is_occupied())
                    continue;

                const auto bulk_neighbors{ static_cast<std::size_t>(
                    std::ranges::count_if(crystal.neighbors(site), [](auto neighbor) {
                        return neighbor.is_occupied() and neighbor.is_bulk();
                    })) };

                if (add)
                {
                    sites_ += site.is_surface();
                    sites_ -= bulk_neighbors;
                    bonds_ += site.vacant_neighbors();
                    bonds_ -= site.coordination();
                }
                else
                {
                    sites_ += bulk_neighbors;
                    sites_ -= site.is_surface();
                    bonds_ += site.coordination();
                    bonds_ -= site.vacant_neighbors();
                }
            }
        }

        std::size_t sites_{}, bonds_{};
    };
}

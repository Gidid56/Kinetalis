#pragma once
#include <cstddef>
#include "processes.h"
#include "kinetics.h"

#include <string>
#include <utility>

namespace kmc
{
    // A model contains the kinetic model and its statically typed processes.
    template <class Microstate_, class Kinetics_, class Processes_>
    class Model
    {
        static_assert(microstate::IsMicrostate<Microstate_>);
        static_assert(Processes_::template compatible<Microstate_>);

    public:
        using Microstate = Microstate_;
        using Kinetics = Kinetics_;
        using Processes = Processes_;

        static constexpr std::size_t slots_per_site{ Processes::slot_count };
        static constexpr std::size_t invalidation_hops{ Processes::template invalidation_hops<Kinetics> };
        static constexpr bool uniform_invalidation{ Processes::template uniform_invalidation<Kinetics> };
        static constexpr auto geometry_storage{lattice::geometry::storage_of<Kinetics> |
            lattice::geometry::storage_of<Processes>};

        explicit Model(Kinetics kinetics = Kinetics{}, Processes processes = Processes{})
            : kinetics_{ std::move(kinetics) },
              processes_{ std::move(processes) }
        { }

        auto& kinetics(this auto& self) noexcept { return self.kinetics_; }
        auto& processes(this auto& self) noexcept { return self.processes_; }

        // Shared description for batch provenance and setup inspection.
        std::string settings() const
            requires (requires (Kinetics const& k) { k.settings(Processes::categories()); } ||
                      requires (Kinetics const& k) { k.settings(); })
        {
            if constexpr (requires (Kinetics const& k) { k.settings(Processes::categories()); })
                return kinetics_.settings(Processes::categories());
            else
                return kinetics_.settings();
        }

    private:
        Kinetics kinetics_;
        Processes processes_;
    };
}

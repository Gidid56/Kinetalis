#pragma once
#include "lattice/geometry_pool.h"
#include "simulation/random_engine.h"
#include <functional>
#include <stdexcept>

namespace configuration
{
    // Geometry is deterministic; the physical initialization uses the sample RNG.
    template <class C>
    struct Initialization
    {
        lattice::Specification geometry;
        std::function<C(lattice::SharedGeometry, simulation::RandomEngine&)> initialize;

        C create(simulation::RandomEngine& rng, lattice::GeometryPool* pool = nullptr) const
        {
            auto shared{ pool ? pool->get(geometry) : std::make_shared<lattice::Geometry const>(geometry) };
            auto state{ initialize(shared, rng) };
            if (&state.geometry() != shared.get())
                throw std::logic_error{ "Initialization must use the supplied geometry." };
            return state;
        }
    };
}

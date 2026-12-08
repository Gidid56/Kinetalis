#pragma once
#include "lattice/geometry_pool.h"
#include "simulation/random_engine.h"
#include <functional>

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
            return initialize(pool ? pool->get(geometry) : lattice::make_geometry(geometry), rng);
        }
    };
}

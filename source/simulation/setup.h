#pragma once
#include "lattice/geometry.h"
#include "random_engine.h"
#include "types.h"

#include <functional>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>

template <class ModelT>
struct simulation::Setup
{
    std::string name{};
    using Microstate = typename ModelT::MicrostateType;
    std::optional<lattice::Specification> geometry;
    std::function<Microstate(lattice::SharedGeometry, simulation::RandomEngine&)> initialize;
    ModelT model{};
    std::optional<simulation::Seed> seed;

    Microstate create_microstate(simulation::RandomEngine& rng, lattice::GeometryCache* cache = nullptr) const
    {
        if (not geometry or not initialize)
            throw std::logic_error{ "Setup requires a geometry and a microstate initializer." };
        auto shared{ cache ? cache->get(*geometry) : std::make_shared<lattice::Geometry const>(*geometry) };
        auto state{ initialize(shared, rng) };
        if (&state.geometry() != shared.get())
            throw std::logic_error{ "Initialization must use the supplied geometry." };
        return state;
    }
};

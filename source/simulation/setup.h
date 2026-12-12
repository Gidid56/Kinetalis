#pragma once
#include "lattice/geometry.h"
#include "rng.h"
#include "types.h"

#include <functional>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>

template <class Model_>
struct simulation::Setup
{
    using Model = Model_;
    using Microstate = typename Model::Microstate;

    std::string name{};
    std::optional<lattice::Specification> geometry;
    std::function<Microstate(lattice::SharedGeometry, simulation::RNG&)> initialize;
    Model model{};
    std::optional<simulation::Seed> seed;

    Microstate create_microstate(simulation::RNG& rng, lattice::GeometryCache* cache = nullptr) const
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

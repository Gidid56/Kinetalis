#pragma once
#include <utility>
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
    Policy policy{ Policy::performance };

    // The initializer factory declares any required site data.
    lattice::geometry::Storage initializer_geometry_storage{ lattice::geometry::Storage::none };
    lattice::geometry::Storage analysis_geometry_storage{ lattice::geometry::Storage::none };

    lattice::geometry::Storage required_geometry_storage(
        lattice::geometry::Storage additional = lattice::geometry::Storage::none) const
    {
        return lattice::geometry::storage_of<Model> | initializer_geometry_storage | analysis_geometry_storage | additional;
    }

    void prepare_geometry(lattice::geometry::Storage observers,
        lattice::geometry::Storage application = lattice::geometry::Storage::none)
    {
        if (not geometry) throw std::logic_error{"Setup requires a geometry specification."};
        analysis_geometry_storage = observers | application;
    }

    template <class Plan_>
    void prepare_geometry(Plan_ const& plan,
        lattice::geometry::Storage application = lattice::geometry::Storage::none)
    {
        prepare_geometry(plan.geometry_storage(), application);
    }

    lattice::SharedGeometry create_geometry(
        lattice::geometry::Storage additional = lattice::geometry::Storage::none) const
    {
        if (not geometry)
            throw std::logic_error{"Setup requires a geometry specification."};
        return std::make_shared<lattice::Geometry const>(*geometry, required_geometry_storage(additional));
    }

    Microstate create_microstate(simulation::RNG& rng, lattice::SharedGeometry shared = {}) const
    {
        if (not geometry or not initialize)
            throw std::logic_error{"Setup requires a geometry and a microstate initializer."};

        if (not shared)
            shared = create_geometry();
        else
        {
            if (not (shared->specification() == *geometry))
                throw std::invalid_argument{"Shared geometry does not match the setup specification."};
            if (not shared->has_storage(required_geometry_storage()))
                throw std::invalid_argument{"Shared geometry does not provide the required site data."};
        }

        auto state{ initialize(shared, rng) };
        if (&state.geometry() != shared.get())
            throw std::logic_error{ "Initialization must use the supplied geometry." };
        return state;
    }
};

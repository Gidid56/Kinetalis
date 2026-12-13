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

    // A type-erased initializer cannot expose static requirements. Its
    // creator declares these explicitly; unknown initializers retain all data.
    lattice::GeometryData initializer_geometry_data{lattice::GeometryData::all};

    void prepare_geometry(lattice::GeometryData observers,
        lattice::GeometryData application = lattice::GeometryData::none)
    {
        if (not geometry) throw std::logic_error{"Setup requires a geometry specification."};
        const auto data{lattice::geometry_data_of<Model>() | initializer_geometry_data |
            observers | application};
        geometry->retain_positions = lattice::requires_data(data, lattice::GeometryData::positions);
        geometry->retain_basis_indices = lattice::requires_data(data, lattice::GeometryData::basis_indices);
    }

    template <class Plan_>
    void prepare_geometry(Plan_ const& plan,
        lattice::GeometryData application = lattice::GeometryData::none)
    {
        prepare_geometry(plan.geometry_data(), application);
    }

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

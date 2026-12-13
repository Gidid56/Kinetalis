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

    // A type-erased initializer cannot expose static requirements. Its
    // creator declares these explicitly; unknown initializers retain all data.
    lattice::GeometryData initializer_geometry_data{lattice::GeometryData::all};
    // Until a plan is selected, direct simulation construction must permit
    // observers whose requirements are not yet known.
    lattice::GeometryData analysis_geometry_data{lattice::GeometryData::all};

    lattice::GeometryData required_geometry_data() const
    {
        return lattice::geometry_data_of<Model>() | initializer_geometry_data | analysis_geometry_data;
    }

    void prepare_geometry(lattice::GeometryData observers,
        lattice::GeometryData application = lattice::GeometryData::none)
    {
        if (not geometry) throw std::logic_error{"Setup requires a geometry specification."};
        analysis_geometry_data = observers | application;
    }

    template <class Plan_>
    void prepare_geometry(Plan_ const& plan,
        lattice::GeometryData application = lattice::GeometryData::none)
    {
        prepare_geometry(plan.geometry_data(), application);
    }

    lattice::SharedGeometry create_geometry() const
    {
        if (not geometry)
            throw std::logic_error{"Setup requires a geometry specification."};
        return std::make_shared<lattice::Geometry const>(*geometry, required_geometry_data());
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
            const auto data{required_geometry_data()};
            if ((lattice::requires_data(data, lattice::GeometryData::positions) and not shared->has_positions()) or
                (lattice::requires_data(data, lattice::GeometryData::basis_indices) and not shared->has_basis_indices()))
                throw std::invalid_argument{"Shared geometry does not provide the required site data."};
        }

        auto state{initialize(shared, rng)};
        if (&state.geometry() != shared.get())
            throw std::logic_error{ "Initialization must use the supplied geometry." };
        return state;
    }
};

#pragma once
#include "lattice/types.h"
#include "simulation/types.h"
#include "kmc/types.h"
#include "kmc/model.h"

#include <functional>
#include <optional>
#include <string>

template <class ModelT>
struct kmc::Setup
{
    std::string name{};
    using Configuration = typename ModelT::ConfigurationType;
    // Each sample initializes its own physical state; geometry may be shared.
    std::function<Configuration(simulation::RandomEngine&)> make_configuration;
    ModelT model{};
    std::optional<simulation::Seed> seed;
};

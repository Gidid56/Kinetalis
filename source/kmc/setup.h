#pragma once
#include "configuration/initialization.h"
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
    std::optional<configuration::Initialization<Configuration>> initialization;
    ModelT model{};
    std::optional<simulation::Seed> seed;
};

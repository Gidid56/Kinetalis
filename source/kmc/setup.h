#pragma once
#include "microstate/initialization.h"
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
    using Microstate = typename ModelT::MicrostateType;
    std::optional<microstate::Initialization<Microstate>> initialization;
    ModelT model{};
    std::optional<simulation::Seed> seed;
};

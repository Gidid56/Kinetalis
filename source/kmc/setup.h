#pragma once
#include "lattice/types.h"
#include "simulation/types.h"
#include "kmc/types.h"
#include "kmc/model.h"

#include <optional>
#include <string>

template <class ModelT>
struct kmc::Setup
{
    std::string name{};
    lattice::Generator make_lattice;
    ModelT model{};
    std::optional<simulation::Seed> seed;
};

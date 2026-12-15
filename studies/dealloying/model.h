#pragma once
#include "processes.h"
#include "kinetics/linear_bond_breaking.h"
#include "kmc/model.h"
#include "kmc/simulation.h"
#include "simulation/setup.h"
#include "batch/campaign.h"

namespace study::dealloying
{
    using Processes = kmc::Processes<
        process::Dissolution<chemistry::Element::Ag>,
        process::Diffusion<chemistry::Element::Ag, chemistry::Element::Au>>;
    using BaseModel = kmc::Model<kinetics::LinearBondBreaking::Microstate,
        kinetics::LinearBondBreaking, Processes>;

    struct Model : BaseModel
    {
        using BaseModel::BaseModel;
    };

    using Setup = simulation::Setup<Model>;
    inline constexpr auto policy{ simulation::Policy::performance };
    using Simulation = kmc::Simulation<Model, policy>;
    using AnalysisPlan = simulation::AnalysisPlan<Simulation>;
    using Campaign = batch::Campaign<Simulation>;
}

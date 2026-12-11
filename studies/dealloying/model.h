#pragma once
#include "process.h"
#include "kinetics/linear_bond_breaking.h"
#include "kmc/model.h"
#include "kmc/simulation.h"
#include "simulation/setup.h"
#include "batch/campaign.h"

namespace studies::dealloying
{
    using Processes = kmc::Processes<process::Dissolution, process::Diffusion>;
    using BaseModel = kmc::Model<kinetics::LinearBondBreaking::MicrostateType,
        kinetics::LinearBondBreaking, Processes>;

    struct Model : BaseModel
    {
        using BaseModel::BaseModel;

        static constexpr bool cache_site_rates{ true };
    };

    using Setup = simulation::Setup<Model>;
    using SimulationType = kmc::RejectionTreeSimulation<Model>;
    using AnalysisPlan = simulation::AnalysisPlan<SimulationType>;
    using Campaign = batch::Campaign<SimulationType>;
}

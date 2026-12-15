#pragma once
#include "kinetics.h"
#include "kmc/model.h"
#include "kmc/simulation.h"
#include "simulation/setup.h"

namespace study::catalysis
{
    using Processes = kmc::Processes<
        process::Adsorption<co>,
        process::DissociativeAdsorption<oxygen, oxygen>,
        process::AssociativeDesorption<co, oxygen>>;
    using Model = kmc::Model<Microstate, Kinetics, Processes>;
    using Simulation = kmc::Simulation<Model>;
    using Setup = simulation::Setup<Model>;
    using AnalysisPlan = simulation::AnalysisPlan<Simulation>;

    using ReactiveProcesses = kmc::Processes<
        process::Adsorption<co>,
        process::DissociativeAdsorption<oxygen, oxygen>,
        process::AssociativeDesorptionSet<
            process::SpeciesPair<co, oxygen>, process::SpeciesPair<oxygen, oxygen>>,
        process::Desorption<co>,
        process::Diffusion<co, oxygen>>;
    using ReactiveModel = kmc::Model<Microstate, Kinetics, ReactiveProcesses>;
    using ReactiveSimulation = kmc::Simulation<ReactiveModel>;
    using ReactiveSetup = simulation::Setup<ReactiveModel>;
    using ReactivePlan = simulation::AnalysisPlan<ReactiveSimulation>;
}

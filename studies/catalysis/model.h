#pragma once
#include "kinetics.h"
#include "kmc/model.h"
#include "kmc/simulation.h"
#include "simulation/setup.h"

namespace studies::catalysis
{
    using Processes = kmc::Processes<process::COAdsorption, process::OxygenAdsorption, process::Oxidation>;
    using Model = kmc::Model<Microstate, Kinetics, Processes>;
    using Simulation = kmc::Simulation<Model>;
    using Setup = simulation::Setup<Model>;
    using AnalysisPlan = simulation::AnalysisPlan<Simulation>;

    using ReactiveProcesses = kmc::Processes<process::COAdsorption, process::OxygenAdsorption,
        process::Oxidation, process::CODesorption, process::OxygenDesorption,
        process::Diffusion<co>, process::Diffusion<oxygen>>;
    using ReactiveModel = kmc::Model<Microstate, Kinetics, ReactiveProcesses>;
    using ReactiveSimulation = kmc::Simulation<ReactiveModel>;
    using ReactiveSetup = simulation::Setup<ReactiveModel>;
    using ReactivePlan = simulation::AnalysisPlan<ReactiveSimulation>;
}

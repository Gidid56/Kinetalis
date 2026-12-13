#pragma once
#include <format>
#include <string>
#include "dealloying/model.h"
#include "dealloying/setups/setups.h"

namespace studies::dealloying::projects::monolayer
{
    struct Dissolution : process::Dissolution
    {
        static constexpr auto geometry_storage{lattice::geometry::Storage::positions};
        Length spacing{ setups::monolayer_spacing({ 1, 1, 1 }) };

        bool is_candidate(auto const& site) const
        {
            return setups::is_monolayer_site(site, spacing) and
                process::Dissolution::is_candidate(site);
        }

        std::string settings() const
        {
            return process::Dissolution::settings() + std::format("\nmonolayer_spacing/m = {}", spacing.value());
        }
    };

    struct Diffusion : process::Diffusion
    {
        static constexpr auto geometry_storage{lattice::geometry::Storage::positions};
        Length spacing{ setups::monolayer_spacing({ 1, 1, 1 }) };

        bool is_candidate(auto const& site) const
        {
            return setups::is_monolayer_site(site, spacing) and
                process::Diffusion::is_candidate(site);
        }

        bool is_candidate(kmc::event::Location const& location, microstate::IsElementMicrostate auto const& crystal) const
        {
            return setups::is_monolayer_site(crystal.site(location.sites()[1]), spacing) and
                process::Diffusion::is_candidate(location, crystal);
        }

        std::string settings() const
        {
            return process::Diffusion::settings() + std::format("\nmonolayer_spacing/m = {}", spacing.value());
        }
    };

    using Model = kmc::Model<kinetics::LinearBondBreaking::Microstate, kinetics::LinearBondBreaking, kmc::Processes<Dissolution, Diffusion>>;
    using Setup = simulation::Setup<Model>;
    using Simulation = kmc::Simulation<Model>;
    using AnalysisPlan = simulation::AnalysisPlan<Simulation>;
    using Campaign = batch::Campaign<Simulation>;

    Setup alloy(physics::Fraction x0, ElectricPotential potential, Length side = 30_nm,
        lattice::MillerIndices surface_orientation = { 1, 1, 1 });
    Setup gas(physics::Fraction coverage, Length side = 30_nm,
        lattice::MillerIndices surface_orientation = { 1, 1, 1 });
    Campaign dealloying();
    Campaign coarsening();
}

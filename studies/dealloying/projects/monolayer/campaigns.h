#pragma once
#include <format>
#include <string>
#include "dealloying/model.h"
#include "dealloying/setups/setups.h"

namespace study::dealloying::project::monolayer
{
    struct Dissolution : process::Dissolution<chemistry::Element::Ag>
    {
        static constexpr auto geometry_storage{lattice::geometry::Storage::positions};
        Length spacing{ setup::monolayer_spacing({ 1, 1, 1 }) };

        bool is_candidate(auto const& site) const
        {
            return setup::is_monolayer_site(site, spacing) and
                process::Dissolution<chemistry::Element::Ag>::is_candidate(site);
        }

        std::string settings() const
        {
            return process::Dissolution<chemistry::Element::Ag>::settings() + std::format("\nmonolayer_spacing/m = {}", spacing.value());
        }
    };

    struct Diffusion : process::Diffusion<chemistry::Element::Ag, chemistry::Element::Au>
    {
        static constexpr auto geometry_storage{lattice::geometry::Storage::positions};
        Length spacing{ setup::monolayer_spacing({ 1, 1, 1 }) };

        bool is_candidate(auto const& site) const
        {
            return setup::is_monolayer_site(site, spacing) and
                process::Diffusion<chemistry::Element::Ag, chemistry::Element::Au>::is_candidate(site);
        }

        bool is_candidate(kmc::event::Location const& location, microstate::IsElementMicrostate auto const& crystal) const
        {
            return setup::is_monolayer_site(crystal.site(location.sites()[1]), spacing) and
                process::Diffusion<chemistry::Element::Ag, chemistry::Element::Au>::is_candidate(location, crystal);
        }

        std::string settings() const
        {
            return process::Diffusion<chemistry::Element::Ag, chemistry::Element::Au>::settings() + std::format("\nmonolayer_spacing/m = {}", spacing.value());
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

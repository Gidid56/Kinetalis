#pragma once
#include "dealloying/model.h"
#include "dealloying/configurations/configurations.h"

namespace studies::dealloying::projects::monolayer
{
    struct Dissolution : process::Dissolution
    {
        double lower_bound{ configurations::monolayer_lower_bound({ 1, 1, 1 }) };

        bool is_candidate(lattice::Site const& site) const
        {
            return configurations::is_monolayer_site(site, lower_bound) and
                process::Dissolution::is_candidate(site);
        }

        std::string settings() const
        {
            return process::Dissolution::settings() + std::format("\nmonolayer_lower_bound/m = {}", lower_bound);
        }
    };

    struct Diffusion : process::Diffusion
    {
        double lower_bound{ configurations::monolayer_lower_bound({ 1, 1, 1 }) };

        bool is_candidate(lattice::Site const& site) const
        {
            return configurations::is_monolayer_site(site, lower_bound) and
                process::Diffusion::is_candidate(site);
        }

        bool is_candidate(kmc::event::Location const& location) const
        {
            return configurations::is_monolayer_site(*location.sites()[1], lower_bound) and
                process::Diffusion::is_candidate(location);
        }

        std::string settings() const
        {
            return process::Diffusion::settings() + std::format("\nmonolayer_lower_bound/m = {}", lower_bound);
        }
    };

    using Model = kmc::Model<kinetics::LinearBondBreaking, kmc::Processes<Dissolution, Diffusion>>;
    using Setup = kmc::Setup<Model>;
    using Campaign = batch::Campaign<Model>;

    Setup alloy(chemistry::Composition::Quantity x0, ElectricPotential potential, Length side = 30_nm,
        lattice::Indices surface_orientation = { 1, 1, 1 });
    Setup gas(chemistry::Composition::Quantity coverage, Length side = 30_nm,
        lattice::Indices surface_orientation = { 1, 1, 1 });
    Campaign dealloying();
    Campaign coarsening();
}

#pragma once
#include "dealloying/model.h"
#include "dealloying/configurations/configurations.h"

namespace studies::dealloying::projects::monolayer
{
    struct Dissolution : process::Dissolution
    {
        bool is_candidate(lattice::Site const& site) const
        {
            return configurations::is_monolayer_site(site) and
                process::Dissolution::is_candidate(site);
        }

        std::string settings() const
        {
            return process::Dissolution::settings() + "\nmonolayer_only = true";
        }
    };

    struct Diffusion : process::Diffusion
    {
        bool is_candidate(lattice::Site const& site) const
        {
            return configurations::is_monolayer_site(site) and
                process::Diffusion::is_candidate(site);
        }

        bool is_candidate(kmc::event::Location const& location) const
        {
            return configurations::is_monolayer_site(*location.sites()[1]) and
                process::Diffusion::is_candidate(location);
        }

        std::string settings() const
        {
            return process::Diffusion::settings() + "\nmonolayer_only = true";
        }
    };

    using Model = kmc::Model<kinetics::LinearBondBreaking, kmc::Processes<Dissolution, Diffusion>>;
    using Setup = kmc::Setup<Model>;
    using Campaign = batch::Campaign<Model>;

    Setup alloy(chemistry::Composition::Quantity x0, ElectricPotential potential, Length side = 30_nm);
    Setup gas(chemistry::Composition::Quantity coverage, Length side = 30_nm);
    Campaign dealloying();
    Campaign coarsening();
}

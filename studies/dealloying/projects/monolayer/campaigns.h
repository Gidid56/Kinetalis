#pragma once
#include "dealloying/model.h"
#include "dealloying/configurations/configurations.h"

namespace studies::dealloying::projects::monolayer
{
    struct Dissolution : process::Dissolution
    {
        double spacing{ configurations::monolayer_spacing({ 1, 1, 1 }) };

        bool is_candidate(lattice::Site const& site) const
        {
            return configurations::is_monolayer_site(site, spacing) and
                process::Dissolution::is_candidate(site);
        }

        std::string settings() const
        {
            return process::Dissolution::settings() + std::format("\nmonolayer_spacing/m = {}", spacing);
        }
    };

    struct Diffusion : process::Diffusion
    {
        double spacing{ configurations::monolayer_spacing({ 1, 1, 1 }) };

        bool is_candidate(lattice::Site const& site) const
        {
            return configurations::is_monolayer_site(site, spacing) and
                process::Diffusion::is_candidate(site);
        }

        bool is_candidate(kmc::event::Location const& location) const
        {
            return configurations::is_monolayer_site(*location.sites()[1], spacing) and
                process::Diffusion::is_candidate(location);
        }

        std::string settings() const
        {
            return process::Diffusion::settings() + std::format("\nmonolayer_spacing/m = {}", spacing);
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

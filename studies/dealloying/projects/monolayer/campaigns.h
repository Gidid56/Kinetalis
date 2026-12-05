#pragma once
#include "dealloying/model.h"
#include <cmath>

namespace studies::dealloying::projects::monolayer
{
    // Pt is an immobile support, not a kinetic species.
    struct Diffusion : process::Diffusion
    {
        bool is_candidate(lattice::Site const& site) const
        {
            using enum chemistry::Element;
            return (site.element() == Ag or site.element() == Au) and
                process::Diffusion::is_candidate(site);
        }

        bool is_candidate(kmc::event::Location const& location) const
        {
            return process::Diffusion::is_candidate(location) and
                std::abs((location.source().position().z() -
                    location.sites()[1]->position().z()).value()) <= lattice::epsilon::length.value();
        }

        std::string settings() const
        {
            return process::Diffusion::settings() + "\nmobile_elements = [Ag, Au]\nin_plane_only = true";
        }
    };

    using Model = kmc::Model<kinetics::LinearBondBreaking, kmc::Processes<process::Dissolution,Diffusion>>;
    using Setup = kmc::Setup<Model>;
    using Campaign = batch::Campaign<Model>;

    Setup alloy(chemistry::Composition::Quantity x0, ElectricPotential potential, Length side = 30_nm);
    Setup gas(chemistry::Composition::Quantity coverage, Length side = 30_nm);
    Campaign dealloying();
    Campaign coarsening();
}

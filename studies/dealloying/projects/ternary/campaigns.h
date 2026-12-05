#pragma once
#include "dealloying/model.h"

namespace studies::dealloying::projects::ternary
{
    // Idealized equivalent less-noble species; Au is retained.
    struct Dissolution : process::Dissolution
    {
        bool is_candidate(lattice::Site const& source) const
        {
            return (source.element() == chemistry::Element::Ag or
                source.element() == chemistry::Element::Cu) and
                source.coordination() <= max_coordination;
        }

        std::string settings() const
        {
            return std::format("elements = [Ag, Cu]\nmax_coordination = {}",max_coordination);
        }
    };

    using Model = kmc::Model<kinetics::LinearBondBreaking,kmc::Processes<Dissolution,process::Diffusion>>;
    using Setup = kmc::Setup<Model>;
    using Campaign = batch::Campaign<Model>;

    Setup nanoparticle(chemistry::Composition composition, ElectricPotential potential,
        physics::quantity::Radius radius = 5_nm);
    Campaign dealloying();
}

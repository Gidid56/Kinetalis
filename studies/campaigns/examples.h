#pragma once
#include "batch/campaign.h"
#include "catalysis/adsorption.h"
#include "catalysis/zgb.h"
#include "dealloying/model.h"
#include "magnetism/model.h"
#include "magnetism/hamiltonian/classical.h"

namespace study::examples
{
    dealloying::Campaign cavity();
    dealloying::Campaign nanoparticle();
    batch::Campaign<catalysis::AdsorptionSimulation> adsorption();
    batch::Campaign<catalysis::ZGBSimulation> zgb();
    magnetism::Campaign<magnetism::model::Ising> ising();
    using Chiral = magnetism::Model<microstate::spin::Heisenberg, magnetism::hamiltonian::Classical>;
    magnetism::Campaign<Chiral> chiral();
}

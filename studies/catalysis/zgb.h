#pragma once
#include "model.h"

namespace study::catalysis
{
    using ZGBProcesses = kmc::Processes<process::COAdsorption, process::OxygenAdsorption,
        process::Oxidation, process::CODesorption, process::OxygenDesorption>;
    inline Kinetics zgb_kinetics(physics::Fraction y = .45)
    {
        y.validate();
        // Two undirected nearest-neighbor pairs per square lattice site.
        // Normalize the O2 impingement probability over these pairs.
        return Kinetics{Kinetics::Parameters{
            .co_adsorption = y * 1_Hz,
            .oxygen_adsorption = physics::complement(y) * .5_Hz,
            .oxidation = 1.e15_Hz,
            .co_desorption = 1.e-13_Hz,
            .oxygen_desorption = 1.e-13_Hz}};
    }

    // Distinguish the arbitrary ZGB time unit from physical oxide kinetics.
    class ZGBKinetics : public Kinetics
    {
    public:
        static constexpr bool arbitrary_time{ true };
        explicit ZGBKinetics(physics::Fraction y = .45) : Kinetics{ zgb_kinetics(y) } {}
    };

    using ZGBModel = kmc::Model<Microstate, ZGBKinetics, ZGBProcesses>;
    using ZGBSimulation = kmc::Simulation<ZGBModel>;
}

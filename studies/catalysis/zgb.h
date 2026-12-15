#pragma once
#include "model.h"

namespace study::catalysis
{
    using ZGBProcesses = kmc::Processes<process::COAdsorption, process::OxygenAdsorption,
        process::Oxidation, process::CODesorption, process::OxygenDesorption>;
    Kinetics zgb_kinetics(physics::Fraction y = .45);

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

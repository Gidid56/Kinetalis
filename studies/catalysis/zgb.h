#pragma once
#include "model.h"

namespace study::catalysis
{
    using ZGBProcesses = kmc::Processes<
        process::Adsorption<co>,
        process::DissociativeAdsorption<oxygen, oxygen>,
        process::AssociativeDesorptionSet<
            process::SpeciesPair<co, oxygen>, process::SpeciesPair<oxygen, oxygen>>,
        process::Desorption<co>>;

    // Distinguish the arbitrary ZGB time unit from physical oxide kinetics.
    class ZGBKinetics : public Kinetics
    {
    public:
        static constexpr bool arbitrary_time{ true };
        explicit ZGBKinetics(physics::Fraction y = .45);
    };

    using ZGBModel = kmc::Model<Microstate, ZGBKinetics, ZGBProcesses>;
    using ZGBSimulation = kmc::Simulation<ZGBModel>;
}

#pragma once
#include "model.h"

namespace study::catalysis
{
    using ZGBProcesses = kmc::Processes<process::Insertion<co>, process::PairInsertion<oxygen, oxygen>,
        process::PairRemoval<co, oxygen>, process::Removal<co>, process::PairRemoval<oxygen, oxygen>>;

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

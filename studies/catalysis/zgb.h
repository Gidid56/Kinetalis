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

        // Infer the impingement fraction from the current rates, including
        // models subsequently configured through Kinetics::set().
        std::string settings() const
        {
            using enum process::Category;
            const auto carbon = rate({adsorption, co}).value();
            const auto oxygen_flux = 2 * rate({dissociative_adsorption, oxygen}).value();
            const auto total = carbon + oxygen_flux;
            return std::format("CO impingement fraction = {}\nTime unit = Arbitrary\n",
                total > 0 ? std::format("{:.10g}", carbon / total) : "Undefined") + Kinetics::settings();
        }
    };

    using ZGBModel = kmc::Model<Molecules, ZGBKinetics, ZGBProcesses>;
    using ZGBSimulation = kmc::Simulation<ZGBModel>;
}

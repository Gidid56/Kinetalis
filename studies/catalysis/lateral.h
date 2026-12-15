#pragma once
#include "adsorption.h"

namespace study::catalysis
{
    // Nearest-neighbor pair energy changes CO desorption, as in the kmos
    // lateral-interaction example. Positive interaction energy is repulsive.
    class LateralKinetics : public AdsorptionKinetics
    {
    public:
        struct Descriptor
        {
            process::Category category;
            std::uint8_t neighbors{};
        };
        static constexpr auto classification{ kmc::Classification::location };
        template <class Process_>
        static constexpr std::size_t rate_invalidation_hops{
            Process_::category == process::Category::co_desorption ? 1u : 0u};

        struct Parameters : AdsorptionKinetics::Parameters
        {
            physics::quantity::Energy interaction{};
        };

        using AdsorptionKinetics::set;

        LateralKinetics();
        explicit LateralKinetics(Parameters parameters)
            : AdsorptionKinetics{ parameters }
        {
            set_interaction(parameters.interaction);
        }

        LateralKinetics& set(Parameters parameters)
        {
            parameters.interaction.validate();
            AdsorptionKinetics::set(static_cast<AdsorptionKinetics::Parameters const&>(parameters));
            interaction_ = parameters.interaction;
            return *this;
        }

        LateralKinetics& set_interaction(physics::quantity::Energy interaction)
        {
            interaction.validate();
            interaction_ = interaction;
            return *this;
        }

        auto interaction() const noexcept { return interaction_; }

        Descriptor classify(auto const& reaction, kmc::event::Location const& event,
            Microstate const& state) const
        {
            if (reaction.category == process::Category::co_adsorption)
                return { reaction.category, 0 };
            std::uint8_t neighbors{};
            for (auto site : state.neighbors(event.source()))
                if (site.species() == co)
                    ++neighbors;
            return { reaction.category, neighbors };
        }

        kmc::RateClassKey key(Descriptor descriptor) const
        {
            if (descriptor.category == process::Category::co_adsorption)
                return 1;
            if (descriptor.category == process::Category::co_desorption and descriptor.neighbors <= 4)
                return 2 + descriptor.neighbors;
            throw std::invalid_argument{"Invalid lateral adsorption descriptor."};
        }

        Descriptor descriptor(kmc::RateClassKey key) const
        {
            if (key == 1)
                return { process::Category::co_adsorption, 0 };
            if (key >= 2 and key <= 6)
                return { process::Category::co_desorption, static_cast<std::uint8_t>(key - 2) };
            throw std::invalid_argument{"Invalid lateral adsorption class."};
        }

        static constexpr std::size_t number_keys() noexcept { return 7; }

        kmc::Rate rate(Descriptor descriptor) const
        {
            if (descriptor.category == process::Category::co_adsorption)
                return adsorption_rate();
            if (descriptor.category != process::Category::co_desorption or descriptor.neighbors > 4)
                throw std::invalid_argument{"Invalid lateral adsorption rate descriptor."};
            if (pressure() == 0_Pa)
                return {};
            const auto energy{ delta_g() + interaction_ * descriptor.neighbors };
            return adsorption_rate() * physics::equation::kinetics::boltzmann_factor(-energy, temperature());
        }


        std::string settings() const
        {
            return AdsorptionKinetics::settings() + std::format("CO-CO nearest-neighbor interaction = {}\n", interaction_);
        }

    private:
        physics::quantity::Energy interaction_{};
    };


    using LateralModel = kmc::Model<Microstate, LateralKinetics, AdsorptionProcesses>;
    using LateralSimulation = kmc::Simulation<LateralModel>;
    using LateralSetup = simulation::Setup<LateralModel>;
    using LateralPlan = simulation::AnalysisPlan<LateralSimulation>;
}

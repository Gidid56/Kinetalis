#pragma once
#include "process.h"
#include "kmc/kinetics.h"
#include <format>
#include <stdexcept>
#include <utility>

namespace studies::catalysis
{
    using namespace physics::unit::literals;

    struct ReactionRates
    {
        kmc::Rate co_adsorption{1_Hz}, oxygen_adsorption{1_Hz}, oxidation{10_Hz};
        kmc::Rate co_desorption{}, oxygen_desorption{}, co_diffusion{}, oxygen_diffusion{};
    };

    class Kinetics : public kmc::Kinetics
    {
    public:
        using Descriptor = process::Category;
        using SlotKey = std::uint8_t;
        static constexpr auto classification{kmc::Classification::location};

        explicit Kinetics(kmc::Rate co_adsorption = 1_Hz, kmc::Rate oxygen_adsorption = 1_Hz,
            kmc::Rate oxidation = 10_Hz)
            : Kinetics{ReactionRates{co_adsorption, oxygen_adsorption, oxidation}}
        {}

        explicit Kinetics(ReactionRates rates) : rates_{rates}
        {
            for (kmc::Rate rate : {rates_.co_adsorption, rates_.oxygen_adsorption, rates_.oxidation,
                rates_.co_desorption, rates_.oxygen_desorption, rates_.co_diffusion, rates_.oxygen_diffusion})
                rate.validate();
        }

        Descriptor classify(auto const& process, kmc::event::Location const&, Microstate const&) const
        {
            return process.category;
        }
        kmc::RateClassKey key(Descriptor descriptor) const
        {
            return static_cast<kmc::RateClassKey>(std::to_underlying(descriptor));
        }
        Descriptor descriptor(kmc::RateClassKey key) const { return static_cast<Descriptor>(key); }
        std::size_t number_keys() const noexcept { return 8; }
        kmc::Rate rate(Descriptor descriptor) const
        {
            switch (descriptor)
            {
                case Descriptor::co_adsorption: return rates_.co_adsorption;
                case Descriptor::oxygen_adsorption: return rates_.oxygen_adsorption;
                case Descriptor::oxidation: return rates_.oxidation;
                case Descriptor::co_desorption: return rates_.co_desorption;
                case Descriptor::oxygen_desorption: return rates_.oxygen_desorption;
                case Descriptor::co_diffusion: return rates_.co_diffusion;
                case Descriptor::oxygen_diffusion: return rates_.oxygen_diffusion;
                default: throw std::invalid_argument{"Unknown catalysis process."};
            }
        }
        void refresh_rates() { refresh_classes([this](auto key) { return rate(descriptor(key)); }); }
        std::string settings() const
        {
            return std::format("CO adsorption per vacancy = {}\nO2 adsorption per vacant pair = {}\nOxidation per CO-O pair = {}\nCO desorption per CO = {}\nO2 desorption per O-O pair = {}\nCO diffusion per CO-vacancy pair = {}\nO diffusion per O-vacancy pair = {}\n",
                rates_.co_adsorption, rates_.oxygen_adsorption, rates_.oxidation,
                rates_.co_desorption, rates_.oxygen_desorption, rates_.co_diffusion, rates_.oxygen_diffusion);
        }

    private:
        ReactionRates rates_;
    };
}

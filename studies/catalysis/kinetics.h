#pragma once
#include "process.h"
#include "kmc/kinetics.h"
#include <format>
#include <stdexcept>
#include <utility>

namespace studies::catalysis
{
    using namespace physics::unit::literals;

    class Kinetics : public kmc::Kinetics
    {
    public:
        using Descriptor = process::Category;
        using SlotKey = std::uint8_t;
        static constexpr auto classification{kmc::Classification::location};

        explicit Kinetics(kmc::Rate co_adsorption = 1_Hz, kmc::Rate oxygen_adsorption = 1_Hz,
            kmc::Rate oxidation = 10_Hz)
            : co_adsorption_{co_adsorption}, oxygen_adsorption_{oxygen_adsorption}, oxidation_{oxidation}
        {
            co_adsorption_.validate();
            oxygen_adsorption_.validate();
            oxidation_.validate();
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
        std::size_t number_keys() const noexcept { return 4; }
        kmc::Rate rate(Descriptor descriptor) const
        {
            switch (descriptor)
            {
                case Descriptor::co_adsorption: return co_adsorption_;
                case Descriptor::oxygen_adsorption: return oxygen_adsorption_;
                case Descriptor::oxidation: return oxidation_;
                default: throw std::invalid_argument{"Unknown catalysis process."};
            }
        }
        void refresh_rates() {}
        std::string settings() const
        {
            return std::format("CO adsorption per vacancy = {}\nO2 adsorption per vacant pair = {}\nOxidation per CO-O pair = {}\n",
                co_adsorption_, oxygen_adsorption_, oxidation_);
        }

    private:
        kmc::Rate co_adsorption_, oxygen_adsorption_, oxidation_;
    };
}

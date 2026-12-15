#pragma once
#include "processes.h"
#include "kmc/kinetics.h"
#include "utility/enums.h"
#include <array>
#include <format>
#include <stdexcept>
#include <utility>

namespace study::catalysis
{
    using namespace physics::unit::literals;

    // Compact one-based rate classes for models with one rate per reaction.
    template <Reaction... categories>
    class ReactionClasses
    {
    public:
        using Descriptor = Reaction;
        static constexpr std::array values{ categories... };

    private:
        // Reaction is a contiguous enum; zero denotes an inactive class.
        static constexpr auto keys_ = [] {
            std::array<kmc::RateClassKey, magic_enum::enum_count<Descriptor>()> result{};
            for (std::size_t i{}; i < values.size(); ++i)
                result[static_cast<std::size_t>(values[i])] = static_cast<kmc::RateClassKey>(i + 1);
            return result;
        }();

    public:

        template <class Process_>
        constexpr Descriptor classify(Process_ const&, Microstate::Site const& source) const
        {
            if constexpr (Process_::reaction != Reaction::none)
                return Process_::reaction;
            else
                return reaction_for<Process_>(source.occupation());
        }

        template <class Process_>
        constexpr Descriptor classify(Process_ const&, kmc::event::Location const& location,
            Microstate const& state) const
        {
            if constexpr (Process_::reaction != Reaction::none)
                return Process_::reaction;
            else
                return reaction_for<Process_>(state.occupation(location.source()));
        }

        constexpr kmc::RateClassKey key(Descriptor descriptor) const
        {
            const auto index{ static_cast<std::size_t>(descriptor) };
            if (index >= keys_.size() or keys_[index] == 0)
                throw std::invalid_argument{"Unknown catalysis process."};
            return keys_[index];
        }

        constexpr Descriptor descriptor(kmc::RateClassKey key) const
        {
            if (key == 0 or key >= number_keys())
                throw std::invalid_argument{"Unknown catalysis rate class."};
            return values[key - 1];
        }

        static constexpr std::size_t number_keys() noexcept { return 1 + values.size(); }
    };

    class Kinetics : public kmc::Kinetics, public ReactionClasses<
        Reaction::co_adsorption, Reaction::oxygen_adsorption,
        Reaction::oxidation, Reaction::co_desorption,
        Reaction::oxygen_desorption, Reaction::co_diffusion,
        Reaction::oxygen_diffusion>
    {
    public:
        using Descriptor = Reaction;
        using SlotKey = std::uint8_t;
        static constexpr auto classification{ kmc::Classification::source };
        template <class Process_>
        static constexpr std::size_t rate_invalidation_hops{ 0 };

        struct Parameters
        {
            kmc::Rate co_adsorption{}, oxygen_adsorption{}, oxidation{};
            kmc::Rate co_desorption{}, oxygen_desorption{}, co_diffusion{}, oxygen_diffusion{};
        };

        Kinetics();
        explicit Kinetics(Parameters parameters) { set(parameters); }

        Kinetics& set(Parameters rates)
        {
            for (auto rate : { rates.co_adsorption, rates.oxygen_adsorption, rates.oxidation,
                rates.co_desorption, rates.oxygen_desorption, rates.co_diffusion, rates.oxygen_diffusion })
                rate.validate();
            using enum Descriptor;
            rates_[co_adsorption] = rates.co_adsorption;
            rates_[oxygen_adsorption] = rates.oxygen_adsorption;
            rates_[oxidation] = rates.oxidation;
            rates_[co_desorption] = rates.co_desorption;
            rates_[oxygen_desorption] = rates.oxygen_desorption;
            rates_[co_diffusion] = rates.co_diffusion;
            rates_[oxygen_diffusion] = rates.oxygen_diffusion;
            return *this;
        }

        kmc::Rate rate(Descriptor descriptor) const
        {
            key(descriptor); // Reject categories without a rate in this model.
            return rates_[descriptor];
        }
        std::string settings() const
        {
            return std::format("CO adsorption per vacancy = {}\nO2 adsorption per vacant pair = {}\nOxidation per CO-O pair = {}\nCO desorption per CO = {}\nO2 desorption per O-O pair = {}\nCO diffusion per CO-vacancy pair = {}\nO diffusion per O-vacancy pair = {}\n",
                rates_[Descriptor::co_adsorption], rates_[Descriptor::oxygen_adsorption], rates_[Descriptor::oxidation],
                rates_[Descriptor::co_desorption], rates_[Descriptor::oxygen_desorption], rates_[Descriptor::co_diffusion], rates_[Descriptor::oxygen_diffusion]);
        }

    private:
        enums::array<Descriptor, kmc::Rate> rates_{};
    };

}

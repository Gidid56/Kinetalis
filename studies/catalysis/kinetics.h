#pragma once
#include "processes.h"
#include "kmc/kinetics.h"
#include <array>
#include <format>
#include <stdexcept>
#include <utility>

namespace study::catalysis
{
    using namespace physics::unit::literals;

    // Compact one-based rate classes for models with one rate per reaction.
    template <ChannelId... channels>
    class ChannelClasses
    {
    public:
        using Descriptor = ChannelId;
        static constexpr std::array values{ channels... };

    private:
        // Channel IDs index the shared catalogue; zero denotes an inactive class.
        static constexpr auto keys_ = [] {
            std::array<kmc::RateClassKey, channel_count> result{};
            for (std::size_t i{}; i < values.size(); ++i)
                result[static_cast<std::size_t>(values[i])] = static_cast<kmc::RateClassKey>(i + 1);
            return result;
        }();

    public:

        template <class Process_>
        constexpr Descriptor classify(Process_ const&, Microstate::Site const& source) const
        {
            if constexpr (channel_id<Process_>() != no_channel)
                return channel_id<Process_>();
            else
                return channel_id<Process_>(source.occupation());
        }

        template <class Process_>
        constexpr Descriptor classify(Process_ const&, kmc::event::Location const& location,
            Microstate const& state) const
        {
            if constexpr (channel_id<Process_>() != no_channel)
                return channel_id<Process_>();
            else
                return channel_id<Process_>(state.occupation(location.source()));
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

    class Kinetics : public kmc::Kinetics, public ChannelClasses<
        channel_id(process::Category::adsorption, co), channel_id(process::Category::adsorption, oxygen, oxygen),
        channel_id(process::Category::desorption, co, oxygen), channel_id(process::Category::desorption, co),
        channel_id(process::Category::desorption, oxygen, oxygen), channel_id(process::Category::diffusion, co),
        channel_id(process::Category::diffusion, oxygen)>
    {
    public:
        using Descriptor = ChannelId;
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
            rates_[channel_id(process::Category::adsorption, co)] = rates.co_adsorption;
            rates_[channel_id(process::Category::adsorption, oxygen, oxygen)] = rates.oxygen_adsorption;
            rates_[channel_id(process::Category::desorption, co, oxygen)] = rates.oxidation;
            rates_[channel_id(process::Category::desorption, co)] = rates.co_desorption;
            rates_[channel_id(process::Category::desorption, oxygen, oxygen)] = rates.oxygen_desorption;
            rates_[channel_id(process::Category::diffusion, co)] = rates.co_diffusion;
            rates_[channel_id(process::Category::diffusion, oxygen)] = rates.oxygen_diffusion;
            return *this;
        }

        kmc::Rate rate(Descriptor descriptor) const
        {
            key(descriptor); // Reject channels without a rate in this model.
            return rates_[descriptor];
        }
        std::string settings() const
        {
            return std::format("CO adsorption per vacancy = {}\nO2 adsorption per vacant pair = {}\nOxidation per CO-O pair = {}\nCO desorption per CO = {}\nO2 desorption per O-O pair = {}\nCO diffusion per CO-vacancy pair = {}\nO diffusion per O-vacancy pair = {}\n",
                rates_[channel_id(process::Category::adsorption, co)],
                rates_[channel_id(process::Category::adsorption, oxygen, oxygen)],
                rates_[channel_id(process::Category::desorption, co, oxygen)],
                rates_[channel_id(process::Category::desorption, co)],
                rates_[channel_id(process::Category::desorption, oxygen, oxygen)],
                rates_[channel_id(process::Category::diffusion, co)],
                rates_[channel_id(process::Category::diffusion, oxygen)]);
        }

    private:
        std::array<kmc::Rate, channel_count> rates_{};
    };

}

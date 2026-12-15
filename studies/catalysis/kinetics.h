#pragma once
#include "processes.h"
#include "kmc/kinetics.h"
#include <format>
#include <stdexcept>
#include <utility>

namespace study::catalysis
{
    using namespace physics::unit::literals;

    namespace kinetics
    {
        using process::Category;

        // The CO/O rate laws distinguish the mechanism and the first occupied
        // species. Pair reactions in these models have oxygen as the partner.
        struct Descriptor
        {
            Category category{};
            SpeciesId species{};
            constexpr bool operator==(Descriptor const&) const = default;
        };

        template <class Process_>
        constexpr Descriptor classify(Process_ const&, SpeciesId occupation)
        {
            if constexpr (Process_::category == Category::dissociative_adsorption or
                Process_::category == Category::associative_desorption)
                static_assert(Process_::partner == oxygen, "The CO/O rate law requires an oxygen partner.");
            if constexpr (Process_::species.size() == 1)
                return { Process_::category, Process_::species.front() };
            else
                return { Process_::category, occupation };
        }

        namespace detail
        {
            // CO is the only molecular adsorption/desorption species in these
            // rate laws. Pair reactions and diffusion use one class per species.
            // Encode the fields directly without reserving impossible CO/O keys.
            inline constexpr std::size_t number_keys{
                1 + 2 + (std::to_underlying(Category::diffusion) - 2) * oxygen };

            constexpr kmc::RateClassKey key(Category category, SpeciesId species)
            {
                if (category <= Category::none or category > Category::diffusion or
                    species < co or species > oxygen)
                    throw std::invalid_argument{"Invalid CO/O rate descriptor."};
                if (category == Category::adsorption or category == Category::desorption)
                {
                    if (species != co)
                        throw std::invalid_argument{"Only CO adsorbs or desorbs as a single molecule."};
                    return std::to_underlying(category);
                }
                return 2 + (std::to_underlying(category) - 3) * oxygen + species;
            }

            constexpr Descriptor descriptor(kmc::RateClassKey key)
            {
                if (key == 0 or key >= number_keys)
                    throw std::out_of_range{"Invalid CO/O rate key."};
                if (key <= 2)
                    return { static_cast<Category>(key), co };
                return { static_cast<Category>(3 + (key - 3) / oxygen),
                    static_cast<SpeciesId>(1 + (key - 3) % oxygen) };
            }
        }
    }

    class Kinetics : public kmc::Kinetics
    {
    public:
        using Descriptor = kinetics::Descriptor;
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
            rates_ = rates;
            return *this;
        }

        template <class Process_>
        constexpr Descriptor classify(Process_ const& process, Microstate::Site const& source) const
        {
            return kinetics::classify(process, source.occupation());
        }

        template <class Process_>
        constexpr Descriptor classify(Process_ const& process, kmc::event::Location const& location,
            Microstate const& state) const
        {
            return kinetics::classify(process, state.occupation(location.source()));
        }

        static constexpr kmc::RateClassKey key(Descriptor d)
        {
            return kinetics::detail::key(d.category, d.species);
        }

        static constexpr Descriptor descriptor(kmc::RateClassKey key)
        {
            return kinetics::detail::descriptor(key);
        }

        static constexpr std::size_t number_keys() noexcept { return kinetics::detail::number_keys; }

        kmc::Rate rate(Descriptor d) const
        {
            using enum process::Category;
            if (d.species != co and d.species != oxygen)
                throw std::invalid_argument{"Unknown CO/O species."};
            switch (d.category)
            {
                case adsorption: if (d.species == co) return rates_.co_adsorption; break;
                case desorption: if (d.species == co) return rates_.co_desorption; break;
                case dissociative_adsorption: if (d.species == oxygen) return rates_.oxygen_adsorption; break;
                case associative_desorption: return d.species == co ? rates_.oxidation : rates_.oxygen_desorption;
                case diffusion: return d.species == co ? rates_.co_diffusion : rates_.oxygen_diffusion;
                default: break;
            }
            throw std::invalid_argument{"No rate for this CO/O process."};
        }

        std::string settings() const
        {
            return std::format("CO adsorption per vacancy = {}\nO2 adsorption per vacant pair = {}\nOxidation per CO-O pair = {}\nCO desorption per CO = {}\nO2 desorption per O-O pair = {}\nCO diffusion per CO-vacancy pair = {}\nO diffusion per O-vacancy pair = {}\n",
                rates_.co_adsorption, rates_.oxygen_adsorption, rates_.oxidation,
                rates_.co_desorption, rates_.oxygen_desorption, rates_.co_diffusion, rates_.oxygen_diffusion);
        }

    private:
        Parameters rates_{};
    };
}

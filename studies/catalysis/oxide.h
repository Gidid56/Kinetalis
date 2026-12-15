#pragma once
#include "model.h"
#include "gas.h"

#include <algorithm>
#include <cassert>
#include <array>
#include <cstdint>
#include <format>
#include <optional>
#include <stdexcept>
#include <type_traits>
#include <utility>

namespace study::catalysis
{
    namespace process
    {
        // PdO has six neighbors; RuO2 has four. Reuse the same local transitions.
        template <class Process_, std::size_t neighbors>
        struct PairProcess : Process_
        {
            static constexpr std::size_t slot_count{ neighbors };
        };

        template <std::size_t n>
        using OxideProcesses = kmc::Processes<COAdsorption, CODesorption,
            PairProcess<OxygenAdsorption, n>, PairProcess<OxygenDesorption, n>,
            PairProcess<Oxidation, n>, PairProcess<CO2Adsorption, n>,
            PairProcess<Diffusion<co>, n>, PairProcess<Diffusion<oxygen>, n>>;
    }

    // Two site types (basis 0 = bridge; 1 = cus or hollow). Energetics in
    // hundredths of eV encode the published discrete interaction catalog
    // without floating-point hashing or comparisons.
    template <bool pdo>
    class OxideKinetics : public kmc::Kinetics
    {
    public:
        static constexpr auto geometry_storage{ lattice::geometry::Storage::basis_indices };
        using SlotKey = std::conditional_t<pdo, std::uint16_t, std::uint8_t>;
        using Energy = physics::quantity::Energy;
        struct Parameters
        {
            kmc::Temperature temperature{};
            physics::quantity::Pressure co_pressure{}, oxygen_pressure{};
            // Reverse CO2 dissociation (CO site, O site: br/br, br/other,
            // other/br, other/other); zero for an open product reservoir.
            std::array<kmc::Rate, 4> co2_dissociation{};
            std::optional<GasReference> reference;
        };

        struct Descriptor
        {
            process::Category category{};
            std::uint8_t first{}, second{};
            int correction{}; // hundredths of eV
        };
        static constexpr auto classification{ kmc::Classification::location };
        template <class Process_>
        static constexpr std::size_t rate_invalidation_hops = [] {
            using enum process::Category;
            if constexpr (not pdo)
                return 0u; // Basis types are immutable.
            else if constexpr (Process_::category == co_desorption)
                return 1u;
            else if constexpr (Process_::category == oxygen_desorption or
                Process_::category == co_diffusion or Process_::category == oxygen_diffusion)
                return 2u;
            else
                return 0u;
        }();
        // Environment-dependent pair rates read one neighbor shell around
        // each endpoint, not the entire two-hop region around the source.
        template <class Process_>
        static constexpr std::size_t rate_source_invalidation_hops{
            std::min<std::size_t>(1, rate_invalidation_hops<Process_>)};

        // A diffusion correction is bounded by five interactions (5 * 28).
        // O2 desorption can involve eleven (11 * 28), so reserve more
        // positive than negative keys without increasing the catalogue.
        static constexpr int offset{ pdo ? 192 : 256 }, stride{ 512 };
        static_assert(not pdo or (offset >= 5 * 28 and stride - offset > 11 * 28));

        OxideKinetics();
        explicit OxideKinetics(Parameters parameters) { set(parameters); }

        OxideKinetics& set(Parameters parameters)
        {
            parameters.temperature.validate<physics::Domain::positive>();
            parameters.co_pressure.validate<physics::Domain::non_negative>();
            parameters.oxygen_pressure.validate<physics::Domain::non_negative>();
            for (auto rate : parameters.co2_dissociation)
                rate.validate();
            if (parameters.reference)
            {
                parameters.reference->co.validate();
                parameters.reference->oxygen.validate();
            }
            set_temperature(parameters.temperature);
            conditions_ = std::move(parameters);
            return *this;
        }

        static int binding(SpeciesId species, std::size_t type)
        {
            constexpr std::array co_binding = pdo ? std::array{ -140, -192 } : std::array{ -160, -130 };
            constexpr std::array o_binding = pdo ? std::array{ -51, -195 } : std::array{ -230, -100 };
            if (species == co)
                return co_binding[bool(type)];
            if (species == oxygen)
                return o_binding[bool(type)];
            return 0;
        }

        static constexpr int interaction(SpeciesId a, std::size_t i, SpeciesId b, std::size_t j)
        {
            if constexpr (not pdo)
                return 0;
            else
            {
                assert(a <= oxygen and b <= oxygen and i < 2 and j < 2);
                // Rogal et al., Table I and Eq. (12): twice the tabulated V
                // in the single-site removal energy (ordered pair convention).
                // Rows and columns: vacant br/h, CO br/h, O br/h.
                static constexpr std::array<std::array<std::int8_t, 6>, 6> interactions{{
                    { 0, 0,  0,  0,  0,  0 },
                    { 0, 0,  0,  0,  0,  0 },
                    { 0, 0, 16, 28, 12, 24 },
                    { 0, 0, 28, 26, 26, 22 },
                    { 0, 0, 12, 26, 16, 16 },
                    { 0, 0, 24, 22, 16, 14 }
                }};
                return interactions[2 * a + i][2 * b + j];
            }
        }

        static int environment(Microstate const& state, lattice::Index index,
            SpeciesId species, lattice::Index exclude)
        {
            if constexpr (pdo)
                return environment(state, index, state.geometry().basis_index(index), species, exclude);
            else
                return 0;
        }

        template <class Reaction_>
        Descriptor classify(Reaction_ const&, kmc::event::Location const& event,
            Microstate const& state) const
        {
            using enum process::Category;
            constexpr auto category{ Reaction_::category };
            constexpr bool single{ category == co_adsorption or category == co_desorption };
            assert(event.size() == (single ? 1u : 2u));
            auto const& geometry{ state.geometry() };
            const auto i{ event.source() };
            const auto j{ single ? i : event.sites()[1] };
            const auto first{ static_cast<std::uint8_t>(geometry.basis_index(i)) };
            const auto second{ single ? first : static_cast<std::uint8_t>(geometry.basis_index(j)) };
            Descriptor d{ category, first, second, 0 };
            // For symmetric O2 pairs the descriptor is independent of index order.
            if constexpr (category == oxygen_adsorption or category == oxygen_desorption)
                if (d.first > d.second)
                    std::swap(d.first, d.second);

            if constexpr (pdo)
            {
                if constexpr (category == co_desorption)
                    d.correction = environment(state, i, first, co, i);
                else if constexpr (category == oxygen_desorption)
                    d.correction = environment(state, i, first, oxygen, j)
                        + environment(state, j, second, oxygen, i)
                        + interaction(oxygen, first, oxygen, second);
                else if constexpr (category == co_diffusion or category == oxygen_diffusion)
                {
                    constexpr auto species{ category == co_diffusion ? co : oxygen };
                    d.correction = environment(state, j, second, species, i)
                        - environment(state, i, first, species, j);
                }
            }
            return d;
        }

        kmc::RateClassKey key(Descriptor d) const
        {
            if (d.first > 1 or d.second > 1 or d.correction < -offset or d.correction >= stride - offset
                or d.category == process::Category::none or d.category > process::Category::co2_adsorption)
                throw std::invalid_argument{"Invalid oxide descriptor."};
            const auto base{ 4 * (static_cast<unsigned>(d.category) - 1) + 2 * d.first + d.second };
            if constexpr (pdo)
                return 1 + base * stride + d.correction + offset;
            else return 1 + base;
        }

        Descriptor descriptor(kmc::RateClassKey key) const
        {
            if (key == 0 or key >= number_keys()) throw std::out_of_range{"Invalid oxide rate key."};
            const auto base{ (key - 1) / (pdo ? stride : 1) };
            const auto correction{ pdo ? static_cast<int>((key - 1) % stride) - offset : 0 };
            return {static_cast<process::Category>(1 + base / 4),
                static_cast<std::uint8_t>((base % 4) / 2),
                static_cast<std::uint8_t>(base % 2), correction};
        }

        static constexpr std::size_t number_keys() noexcept
        {
            return 1 + (magic_enum::enum_count<process::Category>() - 1) * 4 * (pdo ? stride : 1);
        }

        kmc::Rate rate(Descriptor d) const
        {
            using enum process::Category;
            using namespace physics::equation::kinetics;
            const auto t{ temperature() };
            const auto area{pdo ? physics::quantity::Area{ 624_pm * 312_pm }
                : physics::quantity::Area{ 643_pm * 312_pm }};
            const auto gas{ conditions_.reference ? *conditions_.reference : ideal_gas_reference(t) };
            const auto flux = [&](physics::quantity::Pressure pressure, physics::quantity::Mass mass, auto active_area) -> kmc::Rate {
                return impingement_rate(pressure, active_area, mass, t);
            };
            const auto energy = [](int hundredths) -> Energy { return hundredths * 0.01_eV; };
            const auto i{ d.first }, j{ d.second };
            const auto pair{ 2 * i + j };
            const auto co_area{ area / 2u };
            const auto oxygen_area{ area / (pdo ? 3u : 1u) };
            const auto oxygen_barrier{ pdo and i == 0 and j == 0 ? 1.9_eV : 0_eV };
            switch (d.category)
            {
                case co_adsorption:
                    return flux(conditions_.co_pressure, co_mass, co_area);
                case co_desorption:
                    // Evaluate at the reference pressure so the physical
                    // desorption rate is independent of gas pressure.
                    return flux(1_bar, co_mass, co_area) *
                        boltzmann_factor(gas.co - energy(binding(co, i) + d.correction), t);
                case oxygen_adsorption:
                    return flux(conditions_.oxygen_pressure, oxygen_mass, oxygen_area) *
                        boltzmann_factor(oxygen_barrier, t);
                case oxygen_desorption:
                    return flux(1_bar, oxygen_mass, oxygen_area) *
                        boltzmann_factor(gas.oxygen + oxygen_barrier -
                            energy(binding(oxygen, i) + binding(oxygen, j) + d.correction), t);
                case oxidation:
                {
                    // Index order: CO site then O site.
                    constexpr std::array ru{ 150, 80, 120, 90 };
                    constexpr std::array pd{ 100, 90, 50, 160 };
                    return tst_rate(energy((pdo ? pd : ru)[pair]), t);
                }
                case co2_adsorption: return conditions_.co2_dissociation[pair];
                case co_diffusion:
                case oxygen_diffusion:
                {
                    const bool carbon{ d.category == co_diffusion };
                    if constexpr (pdo)
                    {
                        const int base{carbon ? (i == j ? (i ? 60 : 40) : 30)
                            : (i == j ? (i ? 140 : 120) : 10)};
                        const auto species{ carbon ? co : oxygen };
                        const auto delta{ binding(species, j) - binding(species, i) + d.correction };
                        return tst_rate(energy(base + std::max(0, delta)), t);
                    }
                    else
                    {
                        constexpr std::array co_barriers{ 60, 160, 130, 170 };
                        constexpr std::array o_barriers{ 70, 230, 100, 160 };
                        return tst_rate(energy((carbon ? co_barriers : o_barriers)[pair]), t);
                    }
                }
                default: throw std::invalid_argument{"Unknown oxide reaction."};
            }
        }

        std::string settings() const
        {
            return std::format("Oxide = {}\nTemperature = {}\np_CO = {}\np_O2 = {}\n"
                "Gas reference = {}\nCO2 dissociation rates = {}, {}, {}, {}\n",
                pdo ? "PdO(101)" : "RuO2(110)", temperature(), conditions_.co_pressure,
                conditions_.oxygen_pressure, conditions_.reference ? "User supplied" : "Ideal gas RRHO",
                conditions_.co2_dissociation[0], conditions_.co2_dissociation[1],
                conditions_.co2_dissociation[2], conditions_.co2_dissociation[3]);
        }

    private:
        static int environment(Microstate const& state, lattice::Index index,
            std::size_t type, SpeciesId species, lattice::Index exclude)
        {
            auto const& geometry{ state.geometry() };
            int sum{};
            for (auto neighbor : geometry.neighbors(index))
                if (neighbor != exclude)
                    sum += interaction(species, type, state.species(neighbor), geometry.basis_index(neighbor));
            return sum;
        }

        Parameters conditions_{};
    };

    using RuO2Kinetics = OxideKinetics<false>;
    using PdOKinetics = OxideKinetics<true>;
    namespace rate_law
    {
        template <bool pdo>
        inline constexpr typename OxideKinetics<pdo>::Parameters oxide_reference{
            .temperature = 600_K, .co_pressure = 1_bar, .oxygen_pressure = 1_bar};
        inline constexpr auto ruo2 = [] {
            auto parameters{oxide_reference<false>};
            parameters.temperature = 450_K;
            return parameters;
        }();
        inline constexpr auto pdo{oxide_reference<true>};
    }

    template <bool pdo>
    inline OxideKinetics<pdo>::OxideKinetics() : OxideKinetics{rate_law::oxide_reference<pdo>} {}

    using RuO2Model = kmc::Model<Microstate, RuO2Kinetics, process::OxideProcesses<4>>;
    using PdOModel = kmc::Model<Microstate, PdOKinetics, process::OxideProcesses<6>>;
    using RuO2Simulation = kmc::Simulation<RuO2Model>;
    using PdOSimulation = kmc::Simulation<PdOModel>;
}

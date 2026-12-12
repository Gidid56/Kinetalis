#pragma once
#include "model.h"
#include "physics/equations/kinetics.h"

#include <array>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <optional>
#include <format>
#include <stdexcept>
#include <utility>

namespace studies::catalysis
{
    using ZGBProcesses = kmc::Processes<process::COAdsorption, process::OxygenAdsorption,
        process::Oxidation, process::CODesorption, process::OxygenDesorption>;
    inline Kinetics zgb_kinetics(physics::Fraction y = .45)
    {
        y.validate();
        // Two undirected nearest-neighbor pairs per square lattice site.
        // Normalize the O2 impingement probability over these pairs.
        return Kinetics{ReactionRates{
            .co_adsorption = y * 1_Hz,
            .oxygen_adsorption = physics::complement(y) * .5_Hz,
            .oxidation = 1.e15_Hz,
            .co_desorption = 1.e-13_Hz,
            .oxygen_desorption = 1.e-13_Hz}};
    }

    // Distinguish the arbitrary ZGB time unit from physical oxide kinetics.
    class ZGBKinetics : public Kinetics
    {
    public:
        static constexpr bool arbitrary_time{true};
        explicit ZGBKinetics(physics::Fraction y = .45) : Kinetics{zgb_kinetics(y)} {}
    };

    using ZGBModel = kmc::Model<Microstate, ZGBKinetics, ZGBProcesses>;
    using ZGBSimulation = kmc::Simulation<ZGBModel>;

    namespace process
    {
        // PdO has six neighbors; RuO2 has four. Reuse the same local transitions.
        template <class Process_, std::size_t neighbors>
        struct PairProcess : Process_
        {
            static constexpr std::size_t slot_count{neighbors};
        };

        struct CO2Adsorption : NeighborProcess
        {
            static constexpr std::string_view name{"CO2 dissociation"};
            static constexpr auto category{Category::co2_adsorption};
            bool is_candidate(Microstate::Site const& source) const { return source.is_vacant(); }
            bool is_candidate(kmc::event::Location const& event, Microstate const& state) const
            {
                // Directed: CO occupies the source, O the target.
                return state.species(event.sites()[1]) == vacant;
            }
            void execute(kmc::event::Location const& event, Microstate& state) const
            {
                state.set_species(event.source(), co);
                state.set_species(event.sites()[1], oxygen);
            }
            std::string settings() const { return "CO2 + 2* -> CO* + O*"; }
        };

        template <std::size_t n>
        using OxideProcesses = kmc::Processes<COAdsorption, CODesorption,
            PairProcess<OxygenAdsorption, n>, PairProcess<OxygenDesorption, n>,
            PairProcess<Oxidation, n>, PairProcess<CO2Adsorption, n>,
            PairProcess<Diffusion<co>, n>, PairProcess<Diffusion<oxygen>, n>>;
    }

    // Gas chemical potentials at the operating temperature, relative to the
    // electronic molecular energy. A simple ideal-gas RRHO reference at 1 bar;
    // explicit overrides permit use of the original thermochemistry tables.
    struct GasReference
    {
        physics::quantity::Energy co{}, oxygen{};
    };

    inline GasReference ideal_gas_reference(kmc::Temperature temperature)
    {
        using namespace physics::constant;
        temperature.validate<physics::Domain::positive>();
        const double t{(temperature / 1_K).value()};
        const double thermal{(k_B * temperature).value()};
        const auto mu = [&](double mass_u, double rotation, double vibration,
            double symmetry, double degeneracy) {
            const double mass{mass_u * atomic_mass.value()};
            const double lambda{h.value() / std::sqrt(2. * pi.value() * mass * thermal)};
            // Internal partition function relative to the electronic minimum.
            const double log_internal{std::log(degeneracy * t / (symmetry * rotation))
                - vibration / (2. * t) - std::log(-std::expm1(-vibration / t))};
            return physics::quantity::Energy{thermal *
                (std::log(1.e5 * lambda * lambda * lambda / thermal) - log_internal)};
        };
        return {mu(28.0101, 2.766, 3122., 1., 1.),
                mu(31.9988, 2.07, 2256., 2., 3.)};
    }

    struct OxideConditions
    {
        kmc::Temperature temperature{600_K};
        physics::quantity::Pressure co_pressure{1_bar}, oxygen_pressure{1_bar};
        // Reverse CO2 dissociation rates (CO site, O site: br/br, br/other,
        // other/br, other/other). Open-system default: zero product pressure.
        std::array<kmc::Rate, 4> co2_dissociation{};
        std::optional<GasReference> reference;
    };

    // Two site types (basis 0 = bridge; 1 = cus or hollow). Energetics in
    // hundredths of eV encode the published discrete interaction catalog
    // without floating-point hashing or comparisons.
    template <bool pdo>
    class OxideKinetics : public kmc::Kinetics
    {
    public:
        using SlotKey = std::uint16_t;
        using Energy = physics::quantity::Energy;
        struct Descriptor
        {
            process::Category category{};
            std::uint8_t first{}, second{};
            int correction{}; // hundredths of eV
        };
        static constexpr auto classification{kmc::Classification::location};
        static constexpr std::size_t invalidation_hops{pdo ? 2u : 1u};
        static constexpr int offset{256}, stride{512};

        explicit OxideKinetics(OxideConditions conditions = {})
            : conditions_{conditions}
        {
            set_temperature(conditions.temperature);
            conditions_.co_pressure.validate<physics::Domain::non_negative>();
            conditions_.oxygen_pressure.validate<physics::Domain::non_negative>();
            for (auto rate : conditions_.co2_dissociation) rate.validate();
            if (conditions_.reference)
            {
                conditions_.reference->co.validate();
                conditions_.reference->oxygen.validate();
            }
        }

        static int binding(SpeciesId species, std::size_t type)
        {
            if (species == co) return pdo ? (type ? -192 : -140) : (type ? -130 : -160);
            if (species == oxygen) return pdo ? (type ? -195 : -51) : (type ? -100 : -230);
            return 0;
        }

        static int interaction(SpeciesId a, std::size_t i, SpeciesId b, std::size_t j)
        {
            if constexpr (not pdo) return 0;
            if (a == vacant or b == vacant) return 0;
            // Rogal et al., Table I and Eq. (12): twice the tabulated V
            // in the single-site removal energy (ordered pair convention).
            if (a == b)
            {
                if (a == co) return 2 * (i != j ? 14 : (i ? 13 : 8));
                return 2 * (i != j ? 8 : (i ? 7 : 8));
            }
            if (a == co) { std::swap(a, b); std::swap(i, j); }
            return 2 * (i == j ? (i ? 11 : 6) : (i ? 12 : 13));
        }

        static int environment(Microstate const& state, lattice::Index index,
            SpeciesId species, lattice::Index exclude)
        {
            if constexpr (not pdo) return 0;
            const auto type{state.site(index).basis_index()};
            int sum{};
            for (auto neighbor : state.neighbors(index))
                if (neighbor.index() != exclude)
                    sum += interaction(species, type, neighbor.species(), neighbor.basis_index());
            return sum;
        }

        Descriptor classify(auto const& reaction, kmc::event::Location const& event,
            Microstate const& state) const
        {
            using enum process::Category;
            const auto i{event.source()};
            const auto j{event.size() == 2 ? event.sites()[1] : i};
            Descriptor d{reaction.category, static_cast<std::uint8_t>(state.site(i).basis_index()),
                static_cast<std::uint8_t>(state.site(j).basis_index()), 0};
            // For symmetric O2 pairs the descriptor is independent of index order.
            if (d.category == oxygen_adsorption or d.category == oxygen_desorption)
                if (d.first > d.second) std::swap(d.first, d.second);
            if constexpr (pdo)
            {
                switch (d.category)
                {
                    case co_desorption:
                        d.correction = environment(state, i, co, i);
                        break;
                    case oxygen_desorption:
                        d.correction = environment(state, i, oxygen, j)
                            + environment(state, j, oxygen, i)
                            + interaction(oxygen, d.first, oxygen, d.second);
                        break;
                    case co_diffusion:
                    case oxygen_diffusion:
                    {
                        const auto species{d.category == co_diffusion ? co : oxygen};
                        d.correction = environment(state, j, species, i)
                            - environment(state, i, species, j);
                        break;
                    }
                    default: break; // Published forward reaction barriers are constant.
                }
            }
            return d;
        }

        kmc::RateClassKey key(Descriptor d) const
        {
            if (d.first > 1 or d.second > 1 or d.correction < -offset or d.correction >= offset
                or d.category == process::Category::none or d.category > process::Category::co2_adsorption)
                throw std::invalid_argument{"Invalid oxide descriptor."};
            const auto base{4 * (static_cast<unsigned>(d.category) - 1) + 2 * d.first + d.second};
            if constexpr (pdo) return 1 + base * stride + d.correction + offset;
            else return 1 + base;
        }

        Descriptor descriptor(kmc::RateClassKey key) const
        {
            if (key == 0 or key >= number_keys()) throw std::out_of_range{"Invalid oxide rate key."};
            const auto base{(key - 1) / (pdo ? stride : 1)};
            const auto correction{pdo ? static_cast<int>((key - 1) % stride) - offset : 0};
            return {static_cast<process::Category>(1 + base / 4),
                static_cast<std::uint8_t>((base % 4) / 2),
                static_cast<std::uint8_t>(base % 2), correction};
        }

        std::size_t number_keys() const noexcept { return 1 + 8 * 4 * (pdo ? stride : 1); }

        kmc::Rate rate(Descriptor d) const
        {
            using enum process::Category;
            using namespace physics::equations::kinetics;
            const auto t{temperature()};
            const auto area{pdo ? physics::quantity::Area{624_pm * 312_pm}
                : physics::quantity::Area{643_pm * 312_pm}};
            const auto gas{conditions_.reference ? *conditions_.reference : ideal_gas_reference(t)};
            const auto flux = [&](physics::quantity::Pressure pressure, double mass_u, auto active_area) -> kmc::Rate {
                return physics::ensure<physics::Domain::non_negative>(pressure) * active_area /
                    physics::sqrt(2u * physics::constant::pi * mass_u * physics::constant::atomic_mass
                        * physics::constant::k_B * t);
            };
            const auto energy = [](int hundredths) -> Energy { return hundredths * 0.01_eV; };
            const auto i{d.first}, j{d.second};
            const auto pair{2 * i + j};
            const auto co_area{area / 2u};
            const auto oxygen_area{area / (pdo ? 3u : 1u)};
            const auto oxygen_barrier{pdo and i == 0 and j == 0 ? 1.9_eV : 0_eV};
            switch (d.category)
            {
                case co_adsorption:
                    return flux(conditions_.co_pressure, 28.0101, co_area);
                case co_desorption:
                    // Evaluate at the reference pressure so the physical
                    // desorption rate is independent of gas pressure.
                    return flux(1_bar, 28.0101, co_area) *
                        physics::exp((energy(binding(co, i) + d.correction) - gas.co) /
                            (physics::constant::k_B * t));
                case oxygen_adsorption:
                    return flux(conditions_.oxygen_pressure, 31.9988, oxygen_area) *
                        boltzmann_factor(oxygen_barrier, t);
                case oxygen_desorption:
                    return flux(1_bar, 31.9988, oxygen_area) *
                        physics::exp((energy(binding(oxygen, i) + binding(oxygen, j) + d.correction)
                            - gas.oxygen - oxygen_barrier) / (physics::constant::k_B * t));
                case oxidation:
                {
                    // Index order: CO site then O site.
                    constexpr std::array ru{150, 80, 120, 90};
                    constexpr std::array pd{100, 90, 50, 160};
                    return tst_rate(energy((pdo ? pd : ru)[pair]), t);
                }
                case co2_adsorption: return conditions_.co2_dissociation[pair];
                case co_diffusion:
                case oxygen_diffusion:
                {
                    const bool carbon{d.category == co_diffusion};
                    if constexpr (pdo)
                    {
                        const int base{carbon ? (i == j ? (i ? 60 : 40) : 30)
                            : (i == j ? (i ? 140 : 120) : 10)};
                        const auto species{carbon ? co : oxygen};
                        const auto delta{binding(species, j) - binding(species, i) + d.correction};
                        return tst_rate(energy(base + std::max(0, delta)), t);
                    }
                    else
                    {
                        constexpr std::array co_barriers{60, 160, 130, 170};
                        constexpr std::array o_barriers{70, 230, 100, 160};
                        return tst_rate(energy((carbon ? co_barriers : o_barriers)[pair]), t);
                    }
                }
                default: throw std::invalid_argument{"Unknown oxide reaction."};
            }
        }

        void refresh_rates() {}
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
        OxideConditions conditions_;
    };

    using RuO2Kinetics = OxideKinetics<false>;
    using PdOKinetics = OxideKinetics<true>;
    using RuO2Model = kmc::Model<Microstate, RuO2Kinetics, process::OxideProcesses<4>>;
    using PdOModel = kmc::Model<Microstate, PdOKinetics, process::OxideProcesses<6>>;
    using RuO2Simulation = kmc::Simulation<RuO2Model>;
    using PdOSimulation = kmc::Simulation<PdOModel>;
}

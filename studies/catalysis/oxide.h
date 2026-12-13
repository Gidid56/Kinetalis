#pragma once
#include "model.h"
#include "gas.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <format>
#include <optional>
#include <stdexcept>
#include <utility>

namespace studies::catalysis
{
    namespace process
    {
        // PdO has six neighbors; RuO2 has four. Reuse the same local transitions.
        template <class Process_, std::size_t neighbors>
        struct PairProcess : Process_
        {
            static constexpr std::size_t slot_count{neighbors};
        };

        template <std::size_t n>
        using OxideProcesses = kmc::Processes<COAdsorption, CODesorption,
            PairProcess<OxygenAdsorption, n>, PairProcess<OxygenDesorption, n>,
            PairProcess<Oxidation, n>, PairProcess<CO2Adsorption, n>,
            PairProcess<Diffusion<co>, n>, PairProcess<Diffusion<oxygen>, n>>;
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
        static constexpr auto geometry_storage{lattice::geometry::Storage::basis_indices};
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
            constexpr std::array co_binding = pdo ? std::array{-140, -192} : std::array{-160, -130};
            constexpr std::array o_binding = pdo ? std::array{-51, -195} : std::array{-230, -100};
            if (species == co) return co_binding[bool(type)];
            if (species == oxygen) return o_binding[bool(type)];
            return 0;
        }

        static int interaction(SpeciesId a, std::size_t i, SpeciesId b, std::size_t j)
        {
            if constexpr (not pdo) return 0;
            if (a == vacant or b == vacant) return 0;
            // Rogal et al., Table I and Eq. (12): twice the tabulated V
            // in the single-site removal energy (ordered pair convention).
            constexpr std::array co_co{8, 14, 14, 13};
            constexpr std::array o_o{8, 8, 8, 7};
            // Unlike-species pairs are ordered O site first, CO site second.
            constexpr std::array o_co{6, 13, 12, 11};
            if (a == b) return 2 * (a == co ? co_co : o_o)[2 * i + j];
            if (a == co) std::swap(i, j);
            return 2 * o_co[2 * i + j];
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

        std::size_t number_keys() const noexcept
        {
            return 1 + (magic_enum::enum_count<process::Category>() - 1) * 4 * (pdo ? stride : 1);
        }

        kmc::Rate rate(Descriptor d) const
        {
            using enum process::Category;
            using namespace physics::equations::kinetics;
            const auto t{temperature()};
            const auto area{pdo ? physics::quantity::Area{624_pm * 312_pm}
                : physics::quantity::Area{643_pm * 312_pm}};
            const auto gas{conditions_.reference ? *conditions_.reference : ideal_gas_reference(t)};
            const auto flux = [&](physics::quantity::Pressure pressure, physics::quantity::Mass mass, auto active_area) -> kmc::Rate {
                return impingement_rate(pressure, active_area, mass, t);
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

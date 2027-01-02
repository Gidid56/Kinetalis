#include "dealloying/projects/film_detachment/campaigns.h"
#include "dealloying/projects/mechanism/campaigns.h"
#include "dealloying/projects/mechanism/plans.h"
#include "dealloying/projects/mechanism/reference_critical_potential.h"
#include "dealloying/kinetics/parameters.h"
#include "dealloying/analysis/regime.h"
#include "dealloying/analysis/pore_extent.h"
#include "kmc/observers/kinetic_statistics.h"
#include "kmc/observers/site_population.h"
#include "dealloying/setups/setups.h"
#include "dealloying/projects/nanorod/campaigns.h"
#include "dealloying/projects/monolayer/campaigns.h"
#include "kmc/simulation.h"
#include "simulation/analysis_plan.h"
#include "kmc/observers/composition_profile.h"
#include "simulation/limits.h"
#include <boost/ut.hpp>
#include <ranges>
#include <algorithm>
#include <array>
#include <vector>
#include <string>
#include <format>
#include "lattice/types.h"

using Elements = microstate::Elements<>;

namespace ut = boost::ut;
using namespace boost::ut::literals;
using namespace physics::unit::literals;

namespace
{
    using namespace study::dealloying::project;
    using enum chemistry::Element;

    std::size_t count(Elements const& lattice, chemistry::Element element)
    {
        return std::ranges::count_if(lattice.sites(),
            [element](auto const& site) { return site.element() == element; });
    }

    ut::suite<"dealloying.project_campaigns"> campaign_tests = [] {
        "internal cavity initialization supports topology-only geometry"_test = [] {
            auto setup{ study::dealloying::setup::internal_cavity(0.10, 5_nm) };
            simulation::Seed seed{ 1, 2, 3, 4, 5, 6, 7, 8 };
            simulation::RNG rng{ seed };
            setup.prepare_geometry(lattice::geometry::Storage::positions);
            auto const full{ setup.create_microstate(rng) };
            ut::expect(full.center_site().element() == none);
            ut::expect(count(full, none) == std::size_t{1});

            setup.initializer_geometry_storage = lattice::geometry::Storage::none;
            setup.prepare_geometry(lattice::geometry::Storage::none);
            simulation::RNG compact_rng{ seed };
            auto const compact{ setup.create_microstate(compact_rng) };
            ut::expect(compact.center_site().index() == full.center_site().index());
            ut::expect(compact.center_site().element() == none);
            ut::expect(compact.geometry().stored_position_count() == 0u);
            ut::expect(std::ranges::equal(compact.sites(), full.sites(), {},
                &Elements::Site::element, &Elements::Site::element));
            ut::expect(count(compact, none) == std::size_t{1});
            ut::expect(compact.size() == full.size());
        };

        "critical potential validation configures a compact ordered scan"_test = [] {
            auto const campaign{ mechanism::critical_potential_validation() };
            // Scan bounds and replicate counts are research settings, not API contracts.
            ut::expect(campaign.replicate_count > 0u);
            ut::expect(campaign.setups.size() >= 2u);
            if (campaign.setups.size() < 2)
                return;
            const auto first{ campaign.setups.front().model.kinetics().potential() };
            const auto increment{ campaign.setups[1].model.kinetics().potential() - first };
            ut::expect(increment > 0_V);
            for (std::size_t i{}; i < campaign.setups.size(); ++i)
            {
                auto const& setup{ campaign.setups[i] };
                ut::expect(setup.geometry.has_value());
                auto const& kinetics{ setup.model.kinetics() };
                const auto expected{ first + increment * static_cast<double>(i) };
                ut::expect(physics::abs(kinetics.potential() - expected) < 1_uV);
                ut::expect(kinetics.temperature() == 300_K);
            }
            auto plan{ campaign.analysis_plan({}) };
            ut::expect(plan.find<simulation::limit::Runtime>() != nullptr);
            ut::expect(plan.find<study::dealloying::analysis::Regime>() != nullptr);
        };

        "critical potential series use the TST rate law and temperature-adjusted scan"_test = [] {
            using namespace study::dealloying;
            auto const composition{ mechanism::critical_potential_vs_composition() };
            auto const temperature{ mechanism::critical_potential_vs_temperature() };
            constexpr std::size_t potentials{ 21 };
            constexpr std::array<physics::Fraction, 9> compositions{
                0.04, 0.07, 0.10, 0.15, 0.20, 0.25, 0.30, 0.35, 0.40 };
            constexpr std::array temperatures{ 250_K, 275_K, 300_K, 325_K, 350_K };
            constexpr std::array shifts{ 90_mV, 44_mV, 0_mV, -44_mV, -90_mV };

            ut::expect(composition.replicate_count == 20u);
            ut::expect(temperature.replicate_count == 20u);
            ut::expect(composition.setups.size() == potentials * compositions.size());
            ut::expect(temperature.setups.size() == potentials * temperatures.size());
            if (composition.setups.size() != potentials * compositions.size() or
                temperature.setups.size() != potentials * temperatures.size())
                return;

            auto check = [](auto const& setup, auto expected_temperature, auto expected_potential) {
                auto const& law{ setup.model.kinetics() };
                auto const& parameters{ law.electrochemical_parameters() };
                ut::expect(law.temperature() == expected_temperature);
                ut::expect(physics::abs(law.potential() - expected_potential) < 1_uV);
                ut::expect(parameters.reference_potential == kinetics::parameters::tst.reference_potential);
                ut::expect(parameters.charge_transfer_coefficient == physics::Fraction{ 1 });
                ut::expect(parameters.clamp_activation_energy);
                ut::expect(not parameters.prefactors.at(Event::dissolution).has_value());
                ut::expect(not parameters.prefactors.at(Event::diffusion).has_value());
            };

            for (std::size_t i{}; i < compositions.size(); ++i)
                for (std::size_t j{}; j < potentials; ++j)
                    check(composition.setups[i * potentials + j], 300_K,
                        mechanism::reference_critical_potential(compositions[i], 300_K)
                        - 30_mV + static_cast<double>(j) * 2_mV);

            for (std::size_t i{}; i < temperatures.size(); ++i)
                for (std::size_t j{}; j < potentials; ++j)
                    check(temperature.setups[i * potentials + j], temperatures[i],
                        mechanism::reference_critical_potential(0.10, temperatures[i])
                        + shifts[i] - 30_mV + static_cast<double>(j) * 2_mV);
        };

        "rate sensitivity uses TST and independently modulates each kinetic class"_test = [] {
            using namespace study::dealloying;
            using kinetics::coordination::Descriptor;
            constexpr std::array descriptors{
                Descriptor{ Event::dissolution, Ag, 7 },
                Descriptor{ Event::dissolution, Ag, 8 },
                Descriptor{ Event::dissolution, Ag, 9 },
                Descriptor{ Event::dissolution, Ag, 10 },
                Descriptor{ Event::diffusion, Au, 5 },
                Descriptor{ Event::diffusion, Au, 6 },
                Descriptor{ Event::diffusion, Au, 7 }
            };
            constexpr std::array<physics::Ratio, 4> ratios{
                0.5, 1u / physics::constant::sqrt2, physics::constant::sqrt2, 2
            };
            constexpr std::array<std::size_t, 7> counts{ 14, 15, 17, 14, 14, 17, 14 };
            constexpr std::array starts{ -20_mV, -22_mV, -22_mV, -20_mV, -20_mV, -22_mV, -20_mV };
            constexpr std::array shifts{
                std::array{ 0_mV, 0_mV, 0_mV, 0_mV },
                std::array{ 4_mV, 2_mV, -2_mV, -4_mV },
                std::array{ 14_mV, 8_mV, -8_mV, -14_mV },
                std::array{ 0_mV, 0_mV, 0_mV, 0_mV },
                std::array{ 0_mV, 0_mV, 0_mV, 0_mV },
                std::array{ -16_mV, -8_mV, 8_mV, 16_mV },
                std::array{ 0_mV, 0_mV, 0_mV, 0_mV }
            };
            auto const campaign{ mechanism::rate_sensitivity() };
            constexpr std::size_t reference_count{ 14 };
            constexpr std::size_t n_setups{ 434 };
            ut::expect(campaign.replicate_count == 20u);
            ut::expect(campaign.setups.size() == n_setups);
            if (campaign.setups.size() != n_setups)
                return;

            auto check = [](auto const& law, auto expected_potential) {
                auto const& parameters{ law.electrochemical_parameters() };
                ut::expect(law.temperature() == 300_K);
                ut::expect(physics::abs(law.potential() - expected_potential) < 1_uV);
                ut::expect(parameters.reference_potential == kinetics::parameters::tst.reference_potential);
                ut::expect(parameters.charge_transfer_coefficient == physics::Fraction{ 1 });
                ut::expect(parameters.clamp_activation_energy);
                ut::expect(not parameters.prefactors.at(Event::dissolution).has_value());
                ut::expect(not parameters.prefactors.at(Event::diffusion).has_value());
            };
            auto const center{ mechanism::reference_critical_potential(0.10, 300_K) };
            for (std::size_t j{}; j < reference_count; ++j)
                check(campaign.setups[j].model.kinetics(), center - 20_mV + static_cast<double>(j) * 2_mV);

            auto reference_setup{ study::dealloying::setup::internal_cavity(0.10, center, 300_K) };
            auto& reference{ reference_setup.model.kinetics() };
            reference.set(kinetics::parameters::tst);
            std::size_t index{ reference_count };
            for (std::size_t d{}; d < descriptors.size(); ++d)
                for (std::size_t r{}; r < ratios.size(); ++r)
                    for (std::size_t j{}; j < counts[d]; ++j)
                    {
                        auto const& law{ campaign.setups[index++].model.kinetics() };
                        check(law, center + starts[d] + shifts[d][r] + static_cast<double>(j) * 2_mV);
                        reference.set_potential(law.potential());
                        for (auto const& descriptor : descriptors)
                        {
                            auto const expected{ descriptor == descriptors[d] ? ratios[r] : physics::Ratio{ 1 } };
                            ut::expect(physics::abs(law.rate(descriptor) / reference.rate(descriptor)
                                - expected) < 1e-12);
                        }
                    }
            ut::expect(index == n_setups);
        };

        "all mechanism regime plans use the same fixed arrest windows"_test = [] {
            using Regime = study::dealloying::analysis::Regime;
            for (auto make_plan : { &mechanism::plan::regime_outcome, &mechanism::plan::amplitude_profiles,
                &mechanism::plan::pore_growth, &mechanism::plan::geometry })
            {
                auto plan{ make_plan({}) };
                auto* arrest{ plan.find<Regime::ArrestFlux>() };
                ut::expect(arrest != nullptr);
                if (arrest)
                {
                    ut::expect(arrest->resolution().min_snapshot_step == 10'000u);
                    ut::expect(arrest->resolution().snapshot_scale_factor == 1.0);
                }
                ut::expect(plan.get<Regime>().resolution().min_snapshot_step == 10u);
                ut::expect(plan.get<Regime>().resolution().snapshot_scale_factor == 1.01);
                ut::expect(plan.settings().find("arrested = 0.0001") != std::string::npos);
            }
        };

        "pore growth synchronizes the four measurement histories"_test = [] {
            auto const campaign{ mechanism::pore_growth() };
            ut::expect(campaign.setups.size() == 28u);
            ut::expect(campaign.replicate_count == 20u);
            constexpr std::array<physics::Fraction, 4> compositions{ 0.07, 0.10, 0.15, 0.20 };
            constexpr std::array overpotentials{
                -40_mV, -20_mV, -10_mV, 0_mV, 10_mV, 20_mV, 40_mV };
            if (campaign.setups.size() != compositions.size() * overpotentials.size())
                return;
            std::size_t index{};
            for (auto x0 : compositions)
                for (auto overpotential : overpotentials)
                {
                    auto const& kinetics{ campaign.setups[index++].model.kinetics() };
                    ut::expect(kinetics.temperature() == 300_K);
                    ut::expect(physics::abs(kinetics.potential()
                        - (mechanism::reference_critical_potential(x0, 300_K) + overpotential)) < 1_uV);
                }
            auto plan{ campaign.analysis_plan({}) };
            auto const resolution{ plan.get<study::dealloying::analysis::Regime>().resolution() };
            auto check_resolution = [&](auto const& observer) {
                ut::expect(observer.resolution().min_snapshot_step == resolution.min_snapshot_step);
                ut::expect(observer.resolution().snapshot_scale_factor == resolution.snapshot_scale_factor);
            };
            check_resolution(plan.get<study::dealloying::analysis::PoreExtent>());
            check_resolution(plan.get<kmc::observer::KineticStatistics>());
            check_resolution(plan.get<kmc::observer::SitePopulation>());
            ut::expect(resolution.min_snapshot_step == 10u);
            ut::expect(resolution.snapshot_scale_factor == 1.01);
            auto const arrest_resolution{ plan.get<study::dealloying::analysis::Regime::ArrestFlux>().resolution() };
            ut::expect(arrest_resolution.min_snapshot_step == 10'000u);
            ut::expect(arrest_resolution.snapshot_scale_factor == 1.0);
            ut::expect(plan.settings().find("save_pore_history = true") != std::string::npos);
            ut::expect(plan.settings().find("arrested = 0.0001") != std::string::npos);
        };

        "pore growth pilot retains the scan and reduces the runtime and replicate count"_test = [] {
            auto const full{ mechanism::pore_growth() };
            auto const pilot{ mechanism::pore_growth_pilot() };
            ut::expect(pilot.setups.size() == full.setups.size());
            ut::expect(pilot.replicate_count == 3u);
            ut::expect(full.replicate_count == 20u);
            ut::expect(pilot.seed == full.seed);
            auto full_plan{ full.analysis_plan({}) };
            ut::expect(full_plan.settings().find(std::format("[duration_limit]\nlimit = {}", 1_h)) != std::string::npos);
            auto plan{ pilot.analysis_plan({}) };
            auto const settings{ plan.settings() };
            ut::expect(settings.find(std::format("[duration_limit]\nlimit = {}", 30_min)) != std::string::npos);
            ut::expect(plan.find<study::dealloying::analysis::Regime>() != nullptr);
            ut::expect(plan.find<study::dealloying::analysis::PoreExtent>() != nullptr);
            ut::expect(plan.find<kmc::observer::KineticStatistics>() != nullptr);
            ut::expect(plan.find<kmc::observer::SitePopulation>() != nullptr);
        };

        "publication and rod campaign matrices are defined"_test = [] {
            const auto uniform{film_detachment::uniform_film()};
            ut::expect(uniform.setups.size() == 1u);
            ut::expect(uniform.replicate_count == 100u);
            auto plan{uniform.analysis_plan({})};
            ut::expect(plan.find<kmc::observer::CompositionProfile>() != nullptr);
            ut::expect(film_detachment::pillar().setups.size() == 1u);
            ut::expect(film_detachment::composition_profiles().setups.size() == 4u);
            ut::expect(film_detachment::decay_length_scan().setups.size() == 5u);
            ut::expect(nanorod::size_scan().setups.size() == 12u);
            ut::expect(nanorod::junction_scan().setups.size() == 12u);
            ut::expect(monolayer::dealloying().setups.size() == 4u);
            ut::expect(monolayer::coarsening().setups.size() == 1u);
        };

        "monolayer events preserve support and vacuum and conserve Au"_test = [] {
            for (auto orientation : { lattice::MillerIndices{1,1,1}, lattice::MillerIndices{0,0,1}, lattice::MillerIndices{1,1,0} })
            for (bool gas : { false, true })
            {
                auto setup{ gas ? monolayer::gas(0.25, 4_nm, orientation) :
                    monolayer::alloy(0.25, 1.05_V, 4_nm, orientation) };
                setup.seed = simulation::Seed{1,2,3,4,5,6,7,8};
                kmc::Simulation<monolayer::Model> sim{setup};
                auto const& crystal{sim.microstate()};
                auto const gold{count(crystal, Au)};
                auto const silver{count(crystal, Ag)};
                std::vector<chemistry::Element> before;
                before.reserve(crystal.sites().size());
                const auto spacing{ study::dealloying::setup::monolayer_spacing(orientation) };
                std::size_t mobile_gold{};
                for (auto const& site : crystal.sites())
                {
                    before.push_back(site.element());
                    if (study::dealloying::setup::is_monolayer_site(site, spacing))
                        mobile_gold += site.element() == Au;
                }
                ut::expect(mobile_gold > 0u);

                simulation::AnalysisPlan<kmc::Simulation<monolayer::Model>> plan;
                plan.add<simulation::limit::Steps>().set_limit(100);
                plan.add<simulation::limit::Rejections>().set_limit(4096);
                sim.run(plan);
                ut::expect(not plan.get<simulation::limit::Rejections>().stop_requested(sim));
                ut::expect(sim.step() > 0u);
                ut::expect(count(crystal, Au) == gold);
                ut::expect(count(crystal, Ag) <= silver);
                for (auto const& site : crystal.sites())
                    if (not study::dealloying::setup::is_monolayer_site(site, spacing))
                        ut::expect(site.element() == before[site.index()]);
            }
        };
    };
}

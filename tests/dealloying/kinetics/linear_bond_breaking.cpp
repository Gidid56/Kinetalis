#include "dealloying/kinetics/linear_bond_breaking.h"
#include "dealloying/kinetics/parameters.h"
#include "dealloying/analysis/descriptor_format.h"
#include "dealloying/model.h"
#include "dealloying/setups/setups.h"
#include "physics/equations/kinetics.h"

#include <algorithm>
#include <array>
#include <set>
#include <format>
#include <cmath>

#include <boost/ut.hpp>
#include <limits>
#include <stdexcept>
#include <string>
#include "physics/physics.h"

using physics::quantity::ElectricPotential;
using physics::quantity::Energy;

namespace ut = boost::ut;
using namespace boost::ut::literals;
using namespace physics::unit::literals;

namespace
{
    using namespace kmc;
    namespace kinetics = study::dealloying::kinetics;

    using enum chemistry::Element;
    using physics::constant::symbol::e;
    using physics::equation::kinetics::boltzmann_factor;
    using physics::equation::kinetics::tst_rate;

    void expect_rate(Rate actual, Rate expected)
    {
        ut::expect(std::abs(actual.value() / expected.value() - 1.0) < 1e-12);
    }

    ut::suite<"kinetics.linear_bond_breaking"> linear_bond_breaking_tests = [] {
        "default bond energy and setter retain the configured value"_test = [] {
            static_assert(kinetics::LinearBondBreaking::Parameters{}.bond_energy == Energy{});
            static_assert(kinetics::parameters::ideal_alloy.bond_energy == 0.15_eV);
            kinetics::LinearBondBreaking model;
            ut::expect(model.bond_parameters().bond_energy == Energy{ 0.15_eV });

            model.set(kinetics::LinearBondBreaking::Parameters{ .bond_energy = 0.20_eV });
            ut::expect(model.bond_parameters().bond_energy == Energy{ 0.20_eV });
            ut::expect(model.settings().find("Linear bond breaking") != std::string::npos);
            ut::expect(kmc::observer::DescriptorFormat<kinetics::LinearBondBreaking::Descriptor>::header() ==
                std::string_view{ "key:event,key:element,key:coordination,key:details" });
        };

        "static keys and CSV labels distinguish all production descriptors"_test = [] {
            kinetics::LinearBondBreaking model;
            using Descriptor = kinetics::LinearBondBreaking::Descriptor;
            using Format = kmc::observer::DescriptorFormat<Descriptor>;
            std::set<RateClassKey> keys;
            std::set<std::string> labels;
            constexpr std::array events{ study::dealloying::Event::diffusion, study::dealloying::Event::dissolution,
                study::dealloying::Event::deposition };

            for (auto event : events)
                for (auto element : kinetics::LinearBondBreaking::elements)
                    for (study::dealloying::Coordination z{}; z < kinetics::LinearBondBreaking::coordination_count; ++z)
                    {
                        Descriptor const descriptor{ event, element, z };
                        auto const key{ model.key(descriptor) };
                        ut::expect(key != RateClassKey{});
                        ut::expect(key < model.number_keys());
                        ut::expect(keys.insert(key).second);
                        ut::expect(model.descriptor(key) == descriptor);
                        auto const label{ std::format("{}_{}_{}", magic_enum::enum_name(event), element,
                            static_cast<unsigned>(z)) };
                        ut::expect(Format::label(descriptor) == label);
                        ut::expect(labels.insert(label).second);
                    }
            ut::expect(ut::eq(keys.size() + 1, model.number_keys()));
        };

        "electrochemical parameters are independent of the calibrated TST preset"_test = [] {
            constexpr kinetics::ElectrochemicalInterface::Parameters uncalibrated{};
            static_assert(uncalibrated.reference_potential == ElectricPotential{});
            static_assert(uncalibrated.solvation_energy == Energy{});
            static_assert(uncalibrated.charge_transfer_coefficient == physics::Fraction{});

            constexpr auto tst{ kinetics::parameters::tst };
            static_assert(tst.reference_potential == 0.535737863990985_V);
            static_assert(tst.solvation_energy == 0.75_eV);
            static_assert(tst.charge_transfer_coefficient == 1);
            static_assert(tst.clamp_activation_energy);
            kinetics::LinearBondBreaking model;
            auto const& parameters{ model.electrochemical_parameters() };
            ut::expect(parameters.reference_potential == tst.reference_potential);
            ut::expect(parameters.solvation_energy == tst.solvation_energy);
            ut::expect(parameters.charge_transfer_coefficient == tst.charge_transfer_coefficient);
            ut::expect(model.potential() == tst.reference_potential);
            for (auto const& prefactor : tst.prefactors)
                ut::expect(not prefactor.has_value());
        };

        "default TST rates retain the original formula"_test = [] {
            kinetics::LinearBondBreaking model;
            for (auto temperature : { 250_K, 300_K, 350_K })
                for (ElectricPotential potential : { 0.0_V, 0.85_V, 1.2_V })
                {
                    model.set_temperature(temperature).set_potential(potential);
                    for (study::dealloying::Coordination n{}; n < kinetics::LinearBondBreaking::coordination_count; ++n)
                    {
                        const Energy barrier{ n * Energy{ 0.15_eV } };
                        expect_rate(model.rate({ study::dealloying::Event::diffusion, Au, n }),
                            tst_rate(barrier, temperature));
                        expect_rate(model.rate({ study::dealloying::Event::dissolution, Ag, n }),
                            tst_rate(std::max<Energy>(
                                Energy{}, barrier - e * (potential - (0.535737863990985_V).as<ElectricPotential>())),
                                temperature));
                    }
                }
        };

        "Erlebacher preset reproduces unclamped constant-prefactor rates"_test = [] {
            static_assert(kinetics::parameters::erlebacher.reference_potential == (0_V).as<ElectricPotential>());
            static_assert(kinetics::parameters::erlebacher.solvation_energy == Energy{});
            static_assert(kinetics::parameters::erlebacher.charge_transfer_coefficient == 1);
            static_assert(not kinetics::parameters::erlebacher.prefactors[study::dealloying::Event::deposition].has_value());
            static_assert(not kinetics::parameters::erlebacher.clamp_activation_energy);
            static_assert(kinetics::parameters::erlebacher.prefactors[study::dealloying::Event::diffusion]
                == 1e13_Hz);
            static_assert(kinetics::parameters::erlebacher.prefactors[study::dealloying::Event::dissolution]
                == 1e4_Hz);
            kinetics::LinearBondBreaking model;
            model.set(kinetics::parameters::erlebacher);

            for (auto temperature : { 250_K, 300_K, 350_K })
                for (ElectricPotential potential : { 0.0_V, 0.85_V, 1.2_V })
                {
                    model.set_temperature(temperature).set_potential(potential);
                    for (study::dealloying::Coordination n{}; n < kinetics::LinearBondBreaking::coordination_count; ++n)
                    {
                        const Energy barrier{ n * Energy{ 0.15_eV } };
                        expect_rate(model.rate({ study::dealloying::Event::diffusion, Au, n }),
                            1e13_Hz * boltzmann_factor(barrier, temperature));
                        expect_rate(model.rate({ study::dealloying::Event::dissolution, Ag, n }),
                            1e4_Hz * boltzmann_factor(Energy{ barrier - e * (potential - (0_V).as<ElectricPotential>()) }, temperature));
                    }
                }
            ut::expect(model.rate({ study::dealloying::Event::dissolution, Ag, 0 }) > 1e4_Hz);
        };

        "diffusion barriers are clamped according to the selected rate law"_test = [] {
            struct Probe : kinetics::ElectrochemicalInterface
            {
                using ElectrochemicalInterface::rate;
            };
            Probe model;
            model.set_temperature(300_K);
            const auto barrier{ Energy{ -0.1_eV } };
            expect_rate(model.rate(study::dealloying::Event::diffusion, Au, barrier),
                tst_rate(Energy{}, 300_K));

            model.set(kinetics::parameters::erlebacher);
            expect_rate(model.rate(study::dealloying::Event::diffusion, Au, barrier),
                1e13_Hz * boltzmann_factor(barrier, 300_K));
        };

        "rate parameters compose independently and retain modulation"_test = [] {
            kinetics::LinearBondBreaking model;
            const kinetics::LinearBondBreaking::Descriptor descriptor{
                study::dealloying::Event::dissolution, Ag, 0 };
            model.set_temperature(300_K).set_potential(0.85_V);
            const auto original{ model.rate(descriptor) };

            auto parameters{ kinetics::parameters::erlebacher };
            parameters.clamp_activation_energy = true;
            model.set(parameters);
            model.set(kinetics::coordination::Modulation{ descriptor, 2 });
            expect_rate(model.rate(descriptor), 2e4_Hz);

            parameters.prefactors[study::dealloying::Event::dissolution] = 0_Hz;
            model.set(parameters);
            ut::expect(model.rate(descriptor) == Rate{});

            model.set(kinetics::parameters::tst);
            expect_rate(model.rate(descriptor), 2u * original);
            ut::expect(model.potential() == 0.85_V);
        };

        "internal cavity setup applies requested modulation or rejects unsupported models"_test = [] {
            namespace setup = study::dealloying::setup;
            const kinetics::LinearBondBreaking::Descriptor selected{ study::dealloying::Event::dissolution, Ag, 9 };
            const kinetics::LinearBondBreaking::Descriptor other{ study::dealloying::Event::dissolution, Ag, 8 };
            const kinetics::coordination::Modulation modulation{ selected, 2 };
            const auto baseline{ setup::internal_cavity(0.10, 0.85_V) };

            [&]<class Kinetics>(Kinetics const& unmodulated) {
                if constexpr (requires (Kinetics& model) { model.set(modulation); })
                {
                    const auto setup{ setup::internal_cavity(0.10, 0.85_V, 300_K, 30_nm, modulation) };
                    Kinetics const& modulated{ setup.model.kinetics() };
                    expect_rate(modulated.rate(selected), 2u * unmodulated.rate(selected));
                    expect_rate(modulated.rate(other), unmodulated.rate(other));
                }
                else
                    ut::expect(ut::throws<std::invalid_argument>([&] {
                        (void)setup::internal_cavity(0.10, 0.85_V, 300_K, 30_nm, modulation);
                    }));
            }(baseline.model.kinetics());
        };

        "deposition retains its TST transmission coefficient"_test = [] {
            kinetics::LinearBondBreaking model;
            model.set_temperature(300_K).set_potential(0.535737863990985_V);
            const kinetics::LinearBondBreaking::Descriptor descriptor{
                study::dealloying::Event::deposition, Ag, 0 };
            const auto full_rate{ model.rate(descriptor) };
            model.set_concentration(0.5_mol / 1_l);
            expect_rate(model.rate(descriptor), full_rate / 2u);
            model.set_concentration(0_mol / 1_l);
            ut::expect(model.rate(descriptor) == Rate{});
        };

        "deposition requires a positive solvation energy"_test = [] {
            kinetics::LinearBondBreaking model;
            model.set(kinetics::parameters::erlebacher);
            const kinetics::LinearBondBreaking::Descriptor descriptor{
                study::dealloying::Event::deposition, Ag, 0 };
            ut::expect(ut::throws<std::domain_error>([&] {
                (void)model.rate(descriptor);
            }));

            auto parameters{ kinetics::parameters::erlebacher };
            parameters.solvation_energy = 0.75_eV;
            model.set(parameters);
            ut::expect(model.rate(descriptor) > Rate{});

            parameters.solvation_energy = -0.1_eV;
            ut::expect(ut::throws<std::domain_error>([&] { model.set(parameters); }));
        };

        "invalid explicit rate prefactors are rejected"_test = [] {
            for (auto prefactor : { Rate{ -1.0 }, Rate{ std::numeric_limits<double>::infinity() },
                                    Rate{ std::numeric_limits<double>::quiet_NaN() } })
            {
                auto parameters{ kinetics::parameters::tst };
                parameters.prefactors[study::dealloying::Event::diffusion] = prefactor;
                ut::expect(ut::throws<std::domain_error>([&] {
                    kinetics::LinearBondBreaking model;
                    model.set(parameters);
                }));
            }
        };

        "rate settings report actual prefactors and clamping"_test = [] {
            kinetics::LinearBondBreaking model;
            auto text{ model.settings() };
            ut::expect(text.find("Clamp activation energy = true") != std::string::npos);
            ut::expect(text.find("diffusion prefactor = k_B T / h") != std::string::npos);
            model.set(kinetics::parameters::erlebacher);
            text = model.settings();
            ut::expect(text.find("Clamp activation energy = false") != std::string::npos);
            ut::expect(text.find("dissolution prefactor = k_B T / h") == std::string::npos);
        };

        "settings report only configured event types"_test = [] {
            kinetics::LinearBondBreaking model;
            auto const text{ model.settings(study::dealloying::Processes::categories()) };
            ut::expect(text.find("diffusion prefactor = ") != std::string::npos);
            ut::expect(text.find("dissolution prefactor = ") != std::string::npos);
            ut::expect(text.find("deposition prefactor = ") == std::string::npos);
            ut::expect(text.find("Concentration = ") == std::string::npos);
            ut::expect(text.find("Solvation energy = ") == std::string::npos);

            constexpr std::array deposition{ study::dealloying::Event::deposition };
            auto const deposition_text{ model.settings(deposition) };
            ut::expect(deposition_text.find("deposition prefactor = ") != std::string::npos);
            ut::expect(deposition_text.find("Concentration = ") != std::string::npos);
            ut::expect(deposition_text.find("Solvation energy = ") != std::string::npos);
            ut::expect(deposition_text.find("diffusion prefactor = ") == std::string::npos);

            model.set(kinetics::coordination::Modulation{ { study::dealloying::Event::deposition, Ag, 0 }, 2 });
            auto const filtered{ model.settings(study::dealloying::Processes::categories()) };
            ut::expect(filtered.find("Modulated kinetic class = ") == std::string::npos);
            auto const standalone{ model.settings() };
            ut::expect(standalone.find("deposition prefactor = ") != std::string::npos);
            ut::expect(standalone.find("Modulated kinetic class = deposition") != std::string::npos);
        };

        "nonfinite bond energies are rejected"_test = [] {
            ut::expect(ut::throws<std::domain_error>([] {
                kinetics::LinearBondBreaking model;
                model.set_bond_energy(
                    Energy{ std::numeric_limits<double>::infinity() });
            }));
            ut::expect(ut::throws<std::domain_error>([] {
                kinetics::LinearBondBreaking model;
                model.set_bond_energy(
                    Energy{ std::numeric_limits<double>::quiet_NaN() });
            }));
        };
    };
}

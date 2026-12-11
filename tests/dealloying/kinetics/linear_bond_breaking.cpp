#include "dealloying/kinetics/linear_bond_breaking.h"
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
    namespace kinetics = studies::dealloying::kinetics;

    using enum chemistry::Element;
    using physics::constant::symbols::e;
    using physics::equations::kinetics::boltzmann_factor;
    using physics::equations::kinetics::tst_rate;

    void expect_rate(Rate actual, Rate expected)
    {
        ut::expect(std::abs(actual.value() / expected.value() - 1.0) < 1e-12);
    }

    ut::suite<"kinetics.linear_bond_breaking"> linear_bond_breaking_tests = [] {
        "default bond energy and setter retain the configured value"_test = [] {
            kinetics::LinearBondBreaking model;
            ut::expect(model.bond_parameters().bond_energy == Energy{ 0.15_eV });

            model.set_bond_energy(0.20_eV);
            ut::expect(model.bond_parameters().bond_energy == Energy{ 0.20_eV });
            ut::expect(model.settings().find("Linear bond breaking") != std::string::npos);
            ut::expect(kmc::observers::DescriptorFormat<kinetics::LinearBondBreaking::Descriptor>::header() ==
                std::string_view{ "key:event,key:element,key:coordination,key:details" });
        };

        "static keys and CSV labels distinguish all production descriptors"_test = [] {
            kinetics::LinearBondBreaking model;
            using Descriptor = kinetics::LinearBondBreaking::Descriptor;
            using Format = kmc::observers::DescriptorFormat<Descriptor>;
            std::set<RateClassKey> keys;
            std::set<std::string> labels;
            constexpr std::array events{ studies::dealloying::Event::diffusion, studies::dealloying::Event::dissolution,
                studies::dealloying::Event::deposition };

            for (auto event : events)
                for (auto element : kinetics::LinearBondBreaking::elements)
                    for (studies::dealloying::Coordination z{}; z < kinetics::LinearBondBreaking::coordination_count; ++z)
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

        "default TST rates retain the original formula"_test = [] {
            kinetics::LinearBondBreaking model;
            for (auto temperature : { 250_K, 300_K, 350_K })
                for (ElectricPotential potential : { 0.0_V, 0.85_V, 1.2_V })
                {
                    model.set_temperature(temperature).set_potential(potential);
                    for (studies::dealloying::Coordination n{}; n < kinetics::LinearBondBreaking::coordination_count; ++n)
                    {
                        const Energy barrier{ n * Energy{ 0.15_eV } };
                        expect_rate(model.rate({ studies::dealloying::Event::diffusion, Au, n }),
                            tst_rate(barrier, temperature));
                        expect_rate(model.rate({ studies::dealloying::Event::dissolution, Ag, n }),
                            tst_rate(std::max<Energy>(
                                Energy{}, barrier - e * (potential - (0.535737863990985_V).as<ElectricPotential>())),
                                temperature));
                    }
                }
        };

        "Erlebacher preset reproduces unclamped constant-prefactor rates"_test = [] {
            static_assert(not kinetics::rate_laws::erlebacher.clamp_activation_energy);
            static_assert(kinetics::rate_laws::erlebacher.prefactors[studies::dealloying::Event::diffusion]
                == 1e13_Hz);
            static_assert(kinetics::rate_laws::erlebacher.prefactors[studies::dealloying::Event::dissolution]
                == 1e4_Hz);
            kinetics::LinearBondBreaking model;
            model.set_electrochemical_parameters(kinetics::rate_laws::erlebacher);

            for (auto temperature : { 250_K, 300_K, 350_K })
                for (ElectricPotential potential : { 0.0_V, 0.85_V, 1.2_V })
                {
                    model.set_temperature(temperature).set_potential(potential);
                    for (studies::dealloying::Coordination n{}; n < kinetics::LinearBondBreaking::coordination_count; ++n)
                    {
                        const Energy barrier{ n * Energy{ 0.15_eV } };
                        expect_rate(model.rate({ studies::dealloying::Event::diffusion, Au, n }),
                            1e13_Hz * boltzmann_factor(barrier, temperature));
                        expect_rate(model.rate({ studies::dealloying::Event::dissolution, Ag, n }),
                            1e4_Hz * boltzmann_factor(Energy{ barrier - e * (potential - (0_V).as<ElectricPotential>()) }, temperature));
                    }
                }
            ut::expect(model.rate({ studies::dealloying::Event::dissolution, Ag, 0 }) > 1e4_Hz);
        };

        "diffusion barriers are clamped according to the selected rate law"_test = [] {
            struct Probe : kinetics::ElectrochemicalInterface
            {
                using ElectrochemicalInterface::rate;
            };
            Probe model;
            model.set_temperature(300_K);
            const auto barrier{ Energy{ -0.1_eV } };
            expect_rate(model.rate(studies::dealloying::Event::diffusion, Au, barrier),
                tst_rate(Energy{}, 300_K));

            model.set_electrochemical_parameters(kinetics::rate_laws::erlebacher);
            expect_rate(model.rate(studies::dealloying::Event::diffusion, Au, barrier),
                1e13_Hz * boltzmann_factor(barrier, 300_K));
        };

        "rate parameters compose independently and retain modulation"_test = [] {
            kinetics::LinearBondBreaking model;
            const kinetics::LinearBondBreaking::Descriptor descriptor{
                studies::dealloying::Event::dissolution, Ag, 0 };
            model.set_temperature(300_K).set_potential(0.85_V);
            const auto original{ model.rate(descriptor) };

            auto parameters{ kinetics::rate_laws::erlebacher };
            parameters.clamp_activation_energy = true;
            model.set_electrochemical_parameters(parameters);
            model.set_modulation({ descriptor, 2 });
            expect_rate(model.rate(descriptor), 2e4_Hz);

            parameters.prefactors[studies::dealloying::Event::dissolution] = 0_Hz;
            model.set_electrochemical_parameters(parameters);
            ut::expect(model.rate(descriptor) == Rate{});

            model.set_electrochemical_parameters(kinetics::rate_laws::tst);
            expect_rate(model.rate(descriptor), 2u * original);
            ut::expect(model.potential() == 0.85_V);
        };

        "internal cavity setup applies requested modulation or rejects unsupported models"_test = [] {
            namespace setups = studies::dealloying::setups;
            const kinetics::LinearBondBreaking::Descriptor selected{ studies::dealloying::Event::dissolution, Ag, 9 };
            const kinetics::LinearBondBreaking::Descriptor other{ studies::dealloying::Event::dissolution, Ag, 8 };
            const kinetics::LinearBondBreaking::Modulation modulation{ selected, 2 };
            const auto baseline{ setups::internal_cavity(0.10, 0.85_V) };

            [&]<class Kinetics>(Kinetics const& unmodulated) {
                if constexpr (requires (Kinetics& model) { model.set_modulation(modulation); })
                {
                    const auto setup{ setups::internal_cavity(0.10, 0.85_V, 300_K, 30_nm, modulation) };
                    Kinetics const& modulated{ setup.model.kinetics() };
                    expect_rate(modulated.rate(selected), 2u * unmodulated.rate(selected));
                    expect_rate(modulated.rate(other), unmodulated.rate(other));
                }
                else
                    ut::expect(ut::throws<std::invalid_argument>([&] {
                        (void)setups::internal_cavity(0.10, 0.85_V, 300_K, 30_nm, modulation);
                    }));
            }(baseline.model.kinetics());
        };

        "deposition retains its TST transmission coefficient"_test = [] {
            kinetics::LinearBondBreaking model;
            model.set_temperature(300_K).set_potential(0.535737863990985_V);
            const kinetics::LinearBondBreaking::Descriptor descriptor{
                studies::dealloying::Event::deposition, Ag, 0 };
            const auto full_rate{ model.rate(descriptor) };
            model.set_concentration(0.5_mol / 1_l);
            expect_rate(model.rate(descriptor), full_rate / 2u);
            model.set_concentration(0_mol / 1_l);
            ut::expect(model.rate(descriptor) == Rate{});
        };

        "invalid explicit rate prefactors are rejected"_test = [] {
            for (auto prefactor : { Rate{ -1.0 }, Rate{ std::numeric_limits<double>::infinity() },
                                    Rate{ std::numeric_limits<double>::quiet_NaN() } })
            {
                auto parameters{ kinetics::rate_laws::tst };
                parameters.prefactors[studies::dealloying::Event::diffusion] = prefactor;
                ut::expect(ut::throws<std::domain_error>([&] {
                    kinetics::LinearBondBreaking model;
                    model.set_electrochemical_parameters(parameters);
                }));
            }
        };

        "rate settings report actual prefactors and clamping"_test = [] {
            kinetics::LinearBondBreaking model;
            auto text{ model.settings() };
            ut::expect(text.find("Clamp activation energy = true") != std::string::npos);
            ut::expect(text.find("diffusion prefactor = k_B T / h") != std::string::npos);
            model.set_electrochemical_parameters(kinetics::rate_laws::erlebacher);
            text = model.settings();
            ut::expect(text.find("Clamp activation energy = false") != std::string::npos);
            ut::expect(text.find("dissolution prefactor = k_B T / h") == std::string::npos);
        };

        "settings report only configured event types"_test = [] {
            kinetics::LinearBondBreaking model;
            auto const text{ model.settings(studies::dealloying::Processes::categories()) };
            ut::expect(text.find("diffusion prefactor = ") != std::string::npos);
            ut::expect(text.find("dissolution prefactor = ") != std::string::npos);
            ut::expect(text.find("deposition prefactor = ") == std::string::npos);
            ut::expect(text.find("Concentration = ") == std::string::npos);
            ut::expect(text.find("Solvation energy = ") == std::string::npos);

            constexpr std::array deposition{ studies::dealloying::Event::deposition };
            auto const deposition_text{ model.settings(deposition) };
            ut::expect(deposition_text.find("deposition prefactor = ") != std::string::npos);
            ut::expect(deposition_text.find("Concentration = ") != std::string::npos);
            ut::expect(deposition_text.find("Solvation energy = ") != std::string::npos);
            ut::expect(deposition_text.find("diffusion prefactor = ") == std::string::npos);

            model.set_modulation({ { studies::dealloying::Event::deposition, Ag, 0 }, 2 });
            auto const filtered{ model.settings(studies::dealloying::Processes::categories()) };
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

#include "dealloying/kinetics/power_law_bond_energy.h"
#include "dealloying/kinetics/linear_bond_breaking.h"
#include "physics/equations/kinetics.h"

#include <boost/ut.hpp>
#include <cmath>
#include <concepts>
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

    using Descriptor = kinetics::PowerLawBondEnergy::Descriptor;

    template <class Kinetics>
    concept HasBondEnergy = requires(Kinetics& model) { model.set_bond_energy(0.15_eV); };

    static_assert(HasBondEnergy<kinetics::LinearBondBreaking>);
    static_assert(not HasBondEnergy<kinetics::PowerLawBondEnergy>);
    static_assert(std::same_as<Descriptor, kinetics::LinearBondBreaking::Descriptor>);
    static_assert(std::derived_from<kinetics::PowerLawBondEnergy, kinetics::StaticCoordination>);
    static_assert(std::derived_from<kinetics::StaticCoordination, kinetics::CoordinationDependent>);
    static_assert(not std::derived_from<kinetics::PowerLawBondEnergy, kinetics::LinearBondBreaking>);

    void expect_energy(Energy actual, Energy expected)
    {
        ut::expect(std::abs(((actual - expected) / 1_eV).value()) < 1e-12);
    }

    void expect_rate(Rate actual, Rate expected)
    {
        ut::expect(std::abs(actual.value() / expected.value() - 1.0) < 1e-12);
    }

    ut::suite<"kinetics.power_law_bond_energy"> power_law_bond_energy_tests = [] {
        "diffusion transition state has coordination two for every element"_test = [] {
            kinetics::PowerLawBondEnergy model;
            static_assert(kinetics::PowerLawBondEnergy::diffusion_transition_state_coordination == 2.0);

            for (auto element : { Ag, Au, Cu })
                for (auto n : { study::dealloying::Coordination{0}, study::dealloying::Coordination{1}, study::dealloying::Coordination{2} })
                    expect_energy(model.lattice_energy_barrier(
                        { study::dealloying::Event::diffusion, element, n }), Energy{ 0_eV });

            expect_energy(model.lattice_energy_barrier(
                { study::dealloying::Event::diffusion, Ag, 6 }), Energy{ 0.7362505481644082_eV });
            expect_energy(model.lattice_energy_barrier(
                { study::dealloying::Event::diffusion, Ag, 9 }), Energy{ 1.0803778230589547_eV });
            expect_energy(model.lattice_energy_barrier(
                { study::dealloying::Event::diffusion, Au, 6 }), Energy{ 0.6795864568475839_eV });
            expect_energy(model.lattice_energy_barrier(
                { study::dealloying::Event::diffusion, Au, 9 }), Energy{ 0.9814613961596104_eV });
            expect_energy(model.lattice_energy_barrier(
                { study::dealloying::Event::diffusion, Cu, 6 }), Energy{ 0.6895234201021916_eV });
        };

        "dissolution retains the full lattice binding energy"_test = [] {
            kinetics::PowerLawBondEnergy model;
            expect_energy(model.lattice_energy_barrier(
                { study::dealloying::Event::dissolution, Ag, 0 }), Energy{ 0_eV });
            expect_energy(model.lattice_energy_barrier(
                { study::dealloying::Event::dissolution, Ag, 9 }), Energy{ 2.8280405915212112_eV });
            expect_energy(model.lattice_energy_barrier(
                { study::dealloying::Event::dissolution, Au, 9 }), Energy{ 3.13154786008453_eV });
        };

        "diffusion rates use the nTS=2 barrier"_test = [] {
            kinetics::PowerLawBondEnergy model;
            model.set_temperature(300_K).set_potential(0.85_V);

            expect_rate(model.rate({ study::dealloying::Event::diffusion, Au, 6 }),
                physics::equation::kinetics::tst_rate(Energy{ 0.6795864568475839_eV }, 300_K));
            expect_rate(model.rate({ study::dealloying::Event::diffusion, Ag, 1 }),
                physics::equation::kinetics::tst_rate(Energy{ 0_eV }, 300_K));
        };

        "electrochemical parameters are independent of bond parameters"_test = [] {
            kinetics::PowerLawBondEnergy power_law;
            auto parameters{ power_law.electrochemical_parameters() };
            parameters.solvation_energy = 0.80_eV;
            power_law.set(parameters);

            ut::expect(
                power_law.electrochemical_parameters().solvation_energy == Energy{ 0.80_eV });

            kinetics::LinearBondBreaking linear;
            auto linear_parameters{ linear.electrochemical_parameters() };
            linear_parameters.solvation_energy = 0.90_eV;
            linear.set(linear_parameters);
            ut::expect(linear.bond_parameters().bond_energy == Energy{ 0.15_eV });
            ut::expect(
                linear.electrochemical_parameters().solvation_energy == Energy{ 0.90_eV });
        };

        "shared coordination classes retain modulation for power-law kinetics"_test = [] {
            kinetics::PowerLawBondEnergy model;
            const Descriptor descriptor{ study::dealloying::Event::diffusion, Au, 6 };
            const Descriptor other{ study::dealloying::Event::diffusion, Au, 9 };
            const auto rate{ model.rate(descriptor) };
            const auto unchanged{ model.rate(other) };
            const auto key{ model.key(descriptor) };
            ut::expect(model.descriptor(key) == descriptor);
            model.set(kinetics::CoordinationDependent::Modulation{ descriptor, 2 });
            expect_rate(model.rate(descriptor), 2u * rate);
            expect_rate(model.rate(other), unchanged);
            ut::expect(model.settings().find("Modulated kinetic class = ") != std::string::npos);
        };

        "Ag9 dissolution matches the original model at equal E and T"_test = [] {
            kinetics::LinearBondBreaking old_model;
            kinetics::PowerLawBondEnergy new_model;

            const auto reference_potential{
                new_model.electrochemical_parameters().reference_potential
            };
            ut::expect(std::abs(
                ((reference_potential -
                    (-0.942302727530226_V).as<ElectricPotential>()) / 1_V).value()) < 1e-12);

            for (auto temperature : { 250_K, 300_K, 350_K })
                for (auto potential : { 0.80_V, 0.85_V, 0.95_V })
                {
                    old_model.set_temperature(temperature).set_potential(potential);
                    new_model.set_temperature(temperature).set_potential(potential);
                    expect_rate(new_model.rate({ study::dealloying::Event::dissolution, Ag, 9 }),
                        old_model.rate({ study::dealloying::Event::dissolution, Ag, 9 }));
                }

            ut::expect(new_model.settings().find("Diffusion TS coordination = 2") !=
                std::string::npos);
        };
    };
}

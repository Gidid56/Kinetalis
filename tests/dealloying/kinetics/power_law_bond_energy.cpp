#include "dealloying/kinetics/power_law_bond_energy.h"
#include "dealloying/kinetics/linear_bond_breaking.h"
#include "physics/equations/kinetics.h"

#include <boost/ut.hpp>
#include <cmath>
#include <string>

namespace ut = boost::ut;
using namespace boost::ut::literals;
using namespace physics::unit::literals;

namespace
{
    using namespace kmc;
    namespace kinetics = studies::dealloying::kinetics;
    using enum chemistry::Element;

    using Descriptor = kinetics::PowerLawBondEnergy::Descriptor;

    void expect_energy(EnergyDifference actual, EnergyDifference expected)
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
                for (auto n : { lattice::Coordination{0}, lattice::Coordination{1}, lattice::Coordination{2} })
                    expect_energy(model.lattice_energy_barrier(
                        { event::Type::diffusion, element, n }), (0_eV).to<EnergyDifference>());

            expect_energy(model.lattice_energy_barrier(
                { event::Type::diffusion, Ag, 6 }), (0.7362505481644082_eV).to<EnergyDifference>());
            expect_energy(model.lattice_energy_barrier(
                { event::Type::diffusion, Ag, 9 }), (1.0803778230589547_eV).to<EnergyDifference>());
            expect_energy(model.lattice_energy_barrier(
                { event::Type::diffusion, Au, 6 }), (0.6795864568475839_eV).to<EnergyDifference>());
            expect_energy(model.lattice_energy_barrier(
                { event::Type::diffusion, Au, 9 }), (0.9814613961596104_eV).to<EnergyDifference>());
            expect_energy(model.lattice_energy_barrier(
                { event::Type::diffusion, Cu, 6 }), (0.6895234201021916_eV).to<EnergyDifference>());
        };

        "dissolution retains the full lattice binding energy"_test = [] {
            kinetics::PowerLawBondEnergy model;
            expect_energy(model.lattice_energy_barrier(
                { event::Type::dissolution, Ag, 0 }), (0_eV).to<EnergyDifference>());
            expect_energy(model.lattice_energy_barrier(
                { event::Type::dissolution, Ag, 9 }), (2.8280405915212112_eV).to<EnergyDifference>());
            expect_energy(model.lattice_energy_barrier(
                { event::Type::dissolution, Au, 9 }), (3.13154786008453_eV).to<EnergyDifference>());
        };

        "diffusion rates use the nTS=2 barrier"_test = [] {
            kinetics::PowerLawBondEnergy model;
            model.set_temperature(300_K).set_potential(0.85_V);

            expect_rate(model.rate({ event::Type::diffusion, Au, 6 }),
                physics::equations::kinetics::tst_rate((0.6795864568475839_eV).to<EnergyDifference>(), 300_K));
            expect_rate(model.rate({ event::Type::diffusion, Ag, 1 }),
                physics::equations::kinetics::tst_rate((0_eV).to<EnergyDifference>(), 300_K));
        };

        "electrochemical constants setter targets the electrochemical base"_test = [] {
            kinetics::PowerLawBondEnergy power_law;
            auto parameters{ power_law.ElectrochemicalInterface::constants() };
            parameters.solvation_energy = (0.80_eV).to<EnergyDifference>();
            power_law.set_constants(parameters);

            ut::expect(
                power_law.ElectrochemicalInterface::constants().solvation_energy == (0.80_eV).to<EnergyDifference>());
            ut::expect(power_law.constants().bond_energy == (0.15_eV).to<EnergyDifference>())
                << "LinearBondBreaking's separate constants must not be overwritten";

            kinetics::LinearBondBreaking linear;
            auto linear_parameters{ linear.ElectrochemicalInterface::constants() };
            linear_parameters.solvation_energy = (0.90_eV).to<EnergyDifference>();
            linear.set_constants(linear_parameters);
            ut::expect(
                linear.ElectrochemicalInterface::constants().solvation_energy == (0.90_eV).to<EnergyDifference>());
        };

        "Ag9 dissolution matches the original model at equal E and T"_test = [] {
            kinetics::LinearBondBreaking old_model;
            kinetics::PowerLawBondEnergy new_model;

            const auto reference_potential{
                new_model.ElectrochemicalInterface::constants().reference_potential
            };
            ut::expect(std::abs(
                ((reference_potential -
                    (-0.942302727530226_V).to<ElectricPotential>()) / 1_V).value()) < 1e-12);

            for (auto temperature : { 250_K, 300_K, 350_K })
                for (auto potential : { 0.80_V, 0.85_V, 0.95_V })
                {
                    old_model.set_temperature(temperature).set_potential(potential);
                    new_model.set_temperature(temperature).set_potential(potential);
                    expect_rate(new_model.rate({ event::Type::dissolution, Ag, 9 }),
                        old_model.rate({ event::Type::dissolution, Ag, 9 }));
                }

            ut::expect(new_model.output_text().find("Diffusion TS coordination = 2") !=
                std::string::npos);
        };
    };
}

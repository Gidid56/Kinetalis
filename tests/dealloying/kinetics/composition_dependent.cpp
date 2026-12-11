#include "dealloying/kinetics/composition_dependent.h"
#include "dealloying/kinetics/linear_bond_breaking.h"
#include "dealloying/analysis/descriptor_format.h"
#include "microstate/atomic/atomic.h"
#include "lattice/specification.h"
#include "physics/equations/kinetics.h"

#include <cmath>

#include <boost/ut.hpp>
#include <stdexcept>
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
    using chemistry::Element;
    using enum chemistry::Element;

    using Descriptor = kinetics::CompositionDependent::Descriptor;

    Descriptor make_descriptor(studies::dealloying::Event type, Element element,
                               studies::dealloying::Coordination ag, studies::dealloying::Coordination au)
    {
        Descriptor result{ type, element, static_cast<studies::dealloying::Coordination>(ag + au), {} };
        result.element_neighbors[0] = ag;
        result.element_neighbors[1] = au;
        return result;
    }

    void expect_rate(kmc::Rate actual, kmc::Rate expected)
    {
        ut::expect(std::abs(actual.value() / expected.value() - 1.0) < 1e-12);
    }

    ut::suite<"kinetics.composition_dependent"> composition_dependent_tests = [] {
        "bond pair keys are symmetric and distinguish different pairs"_test = [] {
            static_assert(kinetics::bond_pair(Ag, Au) == kinetics::bond_pair(Au, Ag));
            static_assert(kinetics::bond_pair(Cu, Ag) == kinetics::bond_pair(Ag, Cu));
            static_assert(kinetics::bond_pair(Ag, Ag) != kinetics::bond_pair(Ag, Au));
            static_assert(kinetics::bond_pair(Ag, Au) != kinetics::bond_pair(Cu, Au));
        };

        "composition model works without globally stored element neighbors"_test = [] {
            kinetics::CompositionDependent model;
            model.set_potential(1.0_V);
            model.set_temperature(300_K);
            ut::expect(ut::eq(model.number_keys(), std::size_t{ 1 }));
        };

        "EMT tangent barriers use bond slopes and z=0 species offsets"_test = [] {
            kinetics::CompositionDependent model;
            model.set_temperature(300_K);
            model.set_potential(model.electrochemical_parameters().reference_potential);

            using physics::equations::kinetics::tst_rate;
            auto const ag6{ make_descriptor(studies::dealloying::Event::diffusion, Ag, 6, 0) };
            auto const au6{ make_descriptor(studies::dealloying::Event::diffusion, Au, 0, 6) };
            auto const mixed{ make_descriptor(studies::dealloying::Event::diffusion, Ag, 5, 1) };

            expect_rate(model.rate(ag6), tst_rate(Energy{ 0.72_eV }, 300_K));
            expect_rate(model.rate(au6), tst_rate(Energy{ 0.90_eV }, 300_K));
            expect_rate(model.rate(mixed), tst_rate(Energy{ 0.751_eV }, 300_K));

            auto const ag6_dissolution{ make_descriptor(studies::dealloying::Event::dissolution, Ag, 6, 0) };
            auto const au6_dissolution{ make_descriptor(studies::dealloying::Event::dissolution, Au, 0, 6) };
            auto const mixed_dissolution{ make_descriptor(studies::dealloying::Event::dissolution, Ag, 5, 1) };
            expect_rate(model.rate(ag6_dissolution), tst_rate(Energy{ 2.46_eV }, 300_K));
            expect_rate(model.rate(au6_dissolution), tst_rate(Energy{ 3.21_eV }, 300_K));
            expect_rate(model.rate(mixed_dissolution), tst_rate(Energy{ 2.491_eV }, 300_K));
            expect_rate(model.rate(make_descriptor(studies::dealloying::Event::dissolution, Ag, 0, 0)),
                tst_rate(Energy{ 1.74_eV }, 300_K));
        };

        "pure Ag9 dissolution matches v0.6.1 reference at every temperature"_test = [] {
            kinetics::LinearBondBreaking old_model;
            kinetics::CompositionDependent new_model;
            ut::expect(std::abs(
                ((new_model.electrochemical_parameters().reference_potential -
                    (-0.934262136009015_V).as<ElectricPotential>()) / 1_V).value()
            ) < 1e-12);

            auto const ag9{ make_descriptor(studies::dealloying::Event::dissolution, Ag, 9, 0) };
            kinetics::LinearBondBreaking::Descriptor old_ag9{
                studies::dealloying::Event::dissolution, Ag, 9
            };

            for (auto temperature : { 250_K, 300_K, 350_K })
            {
                old_model.set_temperature(temperature).set_potential(0.85_V);
                new_model.set_temperature(temperature).set_potential(0.85_V);
                expect_rate(new_model.rate(ag9), old_model.rate(old_ag9));
            }
        };

        "kinetic descriptors distinguish changing element neighbors only when needed"_test = [] {
            lattice::Specification specification{
                .unit_cell = lattice::UnitCell::conventional<lattice::Bravais::cF>(400_pm),
                .scale = lattice::Parameters::all(1600_pm),
                .periodic_boundaries = math::Axis::x | math::Axis::y | math::Axis::z
            };
            auto geometry{ std::make_shared<lattice::Geometry const>(specification) };
            kinetics::CompositionDependent::MicrostateType lattice{ geometry };
            kinetics::LinearBondBreaking::MicrostateType ordinary{ geometry };
            lattice.fill(Au);
            ordinary.fill(Au);
            auto source{ lattice.site(0) };
            auto neighbors{ lattice.neighbors(source) };
            auto it{ neighbors.begin() };
            auto vacancy{ (*it++).index() };
            auto neighbor{ (*it).index() };
            lattice.set_element(vacancy, none);
            ordinary.set_element(vacancy, none);
            const kmc::event::Location location{ source.index() };

            kinetics::CompositionDependent composition;
            kinetics::LinearBondBreaking linear;
            auto const first_composition{ composition.classify(
                studies::dealloying::Event::diffusion, location, lattice) };
            auto const first_linear{ linear.classify(
                studies::dealloying::Event::diffusion, ordinary.site(source.index())) };
            auto const original_coordination{ source.coordination() };

            // The cached element counts distinguish environments with equal total coordination.
            ut::expect(first_composition.element_neighbors[0] == 0);
            ut::expect(first_composition.element_neighbors[1] ==
                original_coordination);

            lattice.set_element(neighbor, Ag);
            ordinary.set_element(neighbor, Ag);
            ut::expect(source.coordination() == original_coordination);

            auto const second_composition{ composition.classify(
                studies::dealloying::Event::diffusion, location, lattice) };
            auto const second_linear{ linear.classify(
                studies::dealloying::Event::diffusion, ordinary.site(source.index())) };

            ut::expect(second_composition.element_neighbors[0] == 1);
            ut::expect(second_composition.element_neighbors[1] ==
                original_coordination - 1);
            ut::expect(first_composition != second_composition)
                << "composition descriptor distinguishes changed neighbor chemistry";
            ut::expect(first_composition.event == studies::dealloying::Event::diffusion);
            ut::expect(kmc::observers::DescriptorFormat<kinetics::CompositionDependent::Descriptor>::label(first_composition) !=
                kmc::observers::DescriptorFormat<kinetics::CompositionDependent::Descriptor>::label(second_composition))
                << "model-owned class labels distinguish neighbor chemistry";
            ut::expect(kmc::observers::DescriptorFormat<kinetics::CompositionDependent::Descriptor>::row(first_composition) !=
                kmc::observers::DescriptorFormat<kinetics::CompositionDependent::Descriptor>::row(second_composition))
                << "CSV metadata preserves model-specific descriptors";
            ut::expect(first_linear == second_linear)
                << "coordination descriptor ignores irrelevant neighbor chemistry";
            ut::expect(ut::eq(composition.number_keys(), std::size_t{ 1 }));
            auto const first_key{ composition.key(first_composition) };
            auto const second_key{ composition.key(second_composition) };
            ut::expect(first_key != second_key);
            ut::expect(ut::eq(composition.number_keys(), std::size_t{ 3 }));
            ut::expect(composition.descriptor(first_key) == first_composition);
            ut::expect(composition.descriptor(second_key) == second_composition);
            ut::expect(composition.rate(first_composition) != composition.rate(second_composition))
                << "composition-dependent rates differ for inequivalent classes";
        };
    };
}

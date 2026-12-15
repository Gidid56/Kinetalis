#include "magnetism/model.h"
#include "magnetism/hamiltonian/classical.h"
#include "magnetism/energy_parameter.h"
#include "magnetism/setups/setups.h"
#include "magnetism/analysis/plans.h"
#include "metropolis/simulation.h"
#include "simulation/limit.h"
#include <boost/ut.hpp>
#include <cmath>
#include <limits>
#include <type_traits>

namespace ut = boost::ut;
using namespace boost::ut::literals;
using namespace physics::unit::literals;

namespace
{
    namespace spin = microstate::spin;
    namespace magnetic = study::magnetism;
    using Energy = physics::quantity::Energy;
    using Index = lattice::Index;
    using Exchange = magnetic::hamiltonian::Exchange;
    using Classical = magnetic::hamiltonian::Classical;

    lattice::Specification specification(bool periodic = true)
    {
        using enum math::Axis;
        return {
            .unit_cell = lattice::UnitCell::conventional<lattice::Bravais::cF>(400_pm),
            .scale = lattice::Parameters::all(1200_pm),
            .periodic_boundaries = periodic ? x | y | z : none
        };
    }

    template <spin::IsValue Value_>
    void check_local_energy()
    {
        using Model = magnetic::Model<Value_>;
        static_assert(metropolis::IsModel<Model>);
        typename Model::Microstate state{specification()};
        simulation::RNG rng{simulation::Seed{1,2,3,4,5,6,7,8}};
        state.fill(rng);
        for (auto exchange : {Energy{10_meV}, Energy{-10_meV}})
        {
            Model model{300_K, Exchange{Exchange::Parameters{.exchange = exchange}}};
            for (unsigned i{}; i < 50; ++i)
            {
                auto const before{model.energy(state)};
                const auto proposal{model.propose(state, rng)};
                const auto delta{model.energy_change(state, proposal)};
                ut::expect(model.energy(state) == before);
                ut::expect(model.hamiltonian().energy(state) == before);
                ut::expect(model.hamiltonian().energy_change(state, proposal.index, proposal.value) == delta);
                model.execute(state, proposal);
                const auto after{model.energy(state)};
                ut::expect(std::abs((after - before - delta).value() / exchange.value()) < 1.e-9);
                ut::expect(state.spin(proposal.index) == proposal.value);
            }
        }
    }

    template <spin::IsValue Value_>
    void check_aligned()
    {
        using Model = magnetic::Model<Value_>;
        for (bool periodic : {false, true})
        {
            typename Model::Microstate state{specification(periodic)};
            const Model model{300_K, Exchange{magnetic::energy_parameter::exchange::ferromagnetic}};
            double bonds{};
            for (auto site : state.geometry().sites())
                bonds += static_cast<double>(state.geometry().neighbor_count(site.index())) / 2.;
            ut::expect(std::abs(model.energy(state).value() / model.hamiltonian().coupling().value() + bonds) < 1.e-9);
        }
    }

    template <spin::IsValue Value_>
    void check_run()
    {
        using Model = magnetic::Model<Value_>;
        using Simulation = metropolis::Simulation<Model>;
        typename Simulation::Setup setup;
        setup.geometry.emplace(specification());
        setup.seed = simulation::Seed{1,2,3,4,5,6,7,8};
        setup.model = Model{300_K, Exchange{magnetic::energy_parameter::exchange::ferromagnetic}};
        setup.initialize = [](lattice::SharedGeometry geometry, simulation::RNG& rng) {
            typename Model::Microstate state{std::move(geometry)};
            state.fill(rng);
            return state;
        };
        Simulation sim{setup}, same{setup};
        typename Simulation::AnalysisPlan plan, other;
        plan.template add<simulation::limit::Attempts>().set_limit(100);
        other.template add<simulation::limit::Attempts>().set_limit(100);
        ut::expect(sim.run(plan) == simulation::Status::analysed);
        ut::expect(same.run(other) == simulation::Status::analysed);
        ut::expect(sim.attempts() == simulation::Step{100});
        ut::expect(sim.step() == same.step());
        ut::expect(sim.rng().state() == same.rng().state());
        for (std::size_t i{}; i < sim.microstate().size(); ++i)
            ut::expect(sim.microstate().spins()[i] == same.microstate().spins()[i]);
    }

    // Deliberately independent of exchange: a test-only onsite field
    // demonstrates the contract without adding another production Hamiltonian.
    struct LocalField
    {
        using State = microstate::Spins<spin::Ising>;
        Energy field{};

        Energy energy(State const& state) const
        {
            double sum{};
            for (auto value : state.spins()) sum += value;
            return -field * sum;
        }

        Energy energy_change(State const& state, Index index, spin::Ising trial) const
        {
            return -field * static_cast<double>(trial - state.spin(index));
        }
    };

    static_assert(magnetic::IsHamiltonianFor<Exchange, microstate::Spins<spin::Ising>>);
    static_assert(magnetic::IsHamiltonianFor<Exchange, microstate::Spins<spin::XY>>);
    static_assert(magnetic::IsHamiltonianFor<Exchange, microstate::Spins<spin::Heisenberg>>);
    static_assert(not magnetic::IsHamiltonianFor<LocalField, microstate::Spins<spin::XY>>);
    static_assert(std::same_as<magnetic::Model<spin::Ising>, magnetic::Model<spin::Ising, Exchange>>);

    template <class Model_>
    void check_study_factories()
    {
        using Sim = magnetic::Simulation<Model_>;
        using Value = typename Model_::Value;
        const Model_ model{300_K, Exchange{magnetic::energy_parameter::exchange::ferromagnetic}};
        const auto moment{2. * physics::constant::bohr_magneton};
        auto aligned = magnetic::setup::aligned(model, magnetic::setup::fcc(1200_pm), {}, moment);
        auto random = magnetic::setup::random(model, magnetic::setup::fcc(1200_pm), moment);
        random.seed = simulation::Seed{1,2,3,4,5,6,7,8};
        Sim ordered{aligned}, disordered{random}, reference{random};
        ut::expect(ordered.microstate().size() > 0u);
        ut::expect(ordered.microstate().magnetic_moment() == moment);
        ut::expect(disordered.microstate().magnetic_moment() == moment);
        ut::expect(ordered.model().temperature() == model.temperature());
        for (std::size_t i{}; i < ordered.microstate().size(); ++i)
        {
            auto const& value = ordered.microstate().spins()[i];
            if constexpr (std::same_as<Value, spin::Ising>)
                ut::expect(value == 1);
            else if constexpr (std::same_as<Value, spin::XY>)
                ut::expect(value == Value::unit_x());
            else
                ut::expect(value == Value::unit_z());
            ut::expect(disordered.microstate().spins()[i] == reference.microstate().spins()[i]);
        }

        auto basic = magnetic::analysis::plan::basic<Model_>({});
        ut::expect(basic.size() == std::size_t{3});
        auto statistics = magnetic::analysis::plan::statistics<Model_>({});
        ut::expect(statistics.size() == std::size_t{4});
        ut::expect(statistics.template find<metropolis::Energy>() != nullptr);
        ut::expect(statistics.template find<metropolis::Acceptance>() != nullptr);
        ut::expect(statistics.template find<magnetic::Magnetization>() != nullptr);
        statistics.template add<simulation::limit::Attempts>().set_limit(10);
        ut::expect(disordered.run(statistics) == simulation::Status::analysed);
        ut::expect(disordered.attempts() == simulation::Step{10});
    }

    template <spin::IsValue Value_>
    void check_anisotropic()
    {
        using Model = magnetic::Model<Value_, Classical>;
        static_assert(metropolis::IsModel<Model>);
        typename Model::Microstate state{specification()};
        simulation::RNG rng{simulation::Seed{1,2,3,4,5,6,7,8}};
        state.fill(rng);
        const Classical pure{Classical::Parameters{magnetic::energy_parameter::exchange::ferromagnetic}};
        const Exchange exchange{magnetic::energy_parameter::exchange::ferromagnetic};
        ut::expect(pure.energy(state) == exchange.energy(state));
        for (auto coupling : {Energy{10_meV}, Energy{-10_meV}})
        {
            Model model{300_K};
            model.hamiltonian().set(Classical::Parameters{Exchange::Parameters{.exchange = coupling}, 2_meV, 1_meV})
                .set_anisotropy({1., 2., 3.});
            model.set(magnetic::MagneticField{2_T, {1., -2., 3.}});
            ut::expect(std::abs(model.hamiltonian().axis().norm().value() - 1.) < 1.e-12);
            for (unsigned i{}; i < 100; ++i)
            {
                const auto before{model.energy(state)};
                const auto proposal{model.propose(state, rng)};
                const auto delta{model.energy_change(state, proposal)};
                model.execute(state, proposal);
                const auto after{model.energy(state)};
                ut::expect(std::abs(((after - before - delta) / Energy{1_meV}).value()) < 1.e-8);
            }
        }

        Model model{300_K};
        model.hamiltonian().set(Classical::Parameters{magnetic::energy_parameter::exchange::ferromagnetic, 2_meV, 1_meV});
        model.set_magnetic_field(1_T);
        auto setup = magnetic::setup::random(model, specification());
        setup.seed = simulation::Seed{1,2,3,4,5,6,7,8};
        magnetic::Simulation<Model> sim{setup};
        ut::expect(not sim.microstate().geometry().has_positions());
        ut::expect(sim.microstate().geometry().has_bond_directions());
        auto plan = magnetic::analysis::plan::statistics<Model>({});
        plan.template add<simulation::limit::Attempts>().set_limit(100);
        ut::expect(sim.run(plan) == simulation::Status::analysed);
        auto const* observer = plan.template find<metropolis::Energy>();
        ut::expect(observer != nullptr);
        if (observer)
            ut::expect(std::abs(((observer->total() - sim.model().energy(sim.microstate())) / Energy{1_meV}).value()) < 1.e-8);
    }

    ut::suite<"magnetism.model"> tests = [] {
        "exchange sampling works without stored geometry data"_test = [] {
            using Model = magnetic::Model<spin::Ising>;
            using Simulation = magnetic::Simulation<Model>;
            static_assert(Model::geometry_storage == lattice::geometry::Storage::none);
            static_assert(magnetic::Model<spin::Heisenberg, Classical>::geometry_storage ==
                lattice::geometry::Storage::bond_directions);
            const Model model{300_K, Exchange{magnetic::energy_parameter::exchange::ferromagnetic}};
            auto setup{magnetic::setup::random(model, specification())};
            setup.seed = simulation::Seed{1,2,3,4,5,6,7,8};
            auto plan{magnetic::analysis::plan::statistics<Model>({})};
            plan.add<simulation::limit::Attempts>().set_limit(100);
            ut::expect(plan.geometry_storage() == lattice::geometry::Storage::none);
            setup.prepare_geometry(plan);
            ut::expect(setup.required_geometry_storage() == lattice::geometry::Storage::none);
            Simulation sim{setup};
            ut::expect(sim.microstate().geometry().stored_position_count() == 0u);
            ut::expect(sim.microstate().geometry().stored_basis_count() == 0u);
            sim.run(plan);
            ut::expect(sim.attempts() == simulation::Step{100});
            const auto observed{plan.get<metropolis::Energy>().total()};
            const auto actual{sim.model().energy(sim.microstate())};
            ut::expect(std::abs((actual - observed).value()) < 1.e-28);
        };

        "chiral Hamiltonian agrees with direct position-based bond evaluation"_test = [] {
            using Model = magnetic::Model<spin::Heisenberg, Classical>;
            const auto parameters{magnetic::energy_parameter::classical::chiral};
            const Classical h{parameters, {1., 2., 3.}};
            const magnetic::MagneticField field{-2_T, {1., -2., 3.}};
            auto direct_energy = [&](auto const& state) {
                Energy total{};
                auto const& geometry{state.geometry()};
                for (Index i{}; i < state.size(); ++i)
                {
                    const auto spin{microstate::spin::precise(state.spin(i))};
                    total -= parameters.anisotropy * spin.dot(h.axis()).square()
                        + physics::equation::magnetism::zeeman_energy(state.magnetic_moment(), field.strength())
                            * spin.dot(field.direction());
                    for (auto j : lattice::forward_neighbors(geometry, i))
                    {
                        const auto other{microstate::spin::precise(state.spin(j))};
                        const Classical::Direction bond{geometry.displacement(i, j).normalized()};
                        total -= parameters.exchange * spin.dot(other)
                            + parameters.dmi * bond.dot(spin.cross(other));
                    }
                }
                return total;
            };
            for (bool periodic : {false, true})
            {
                Model::Microstate state{specification(periodic)};
                simulation::RNG rng{simulation::Seed{1,2,3,4,5,6,7,8}};
                state.fill(rng);
                const Model model{50_K, h};
                for (unsigned i{}; i < 30; ++i)
                {
                    const auto before{direct_energy(state)};
                    ut::expect(std::abs(((h.energy(state, field) - before) / Energy{1_meV}).value()) < 1.e-8);
                    const auto proposal{model.propose(state, rng)};
                    const auto delta{h.energy_change(state, proposal.index, proposal.value, field)};
                    model.execute(state, proposal);
                    const auto after{direct_energy(state)};
                    ut::expect(std::abs(((after - before - delta) / Energy{1_meV}).value()) < 1.e-8);
                }
            }
        };

        "anisotropic exchange local differences agree with full energy"_test = [] {
            check_anisotropic<spin::Ising>();
            check_anisotropic<spin::XY>();
            check_anisotropic<spin::Heisenberg>();
        };

        "anisotropy and Zeeman energies reproduce analytical single-spin differences"_test = [] {
            const Classical h{Classical::Parameters{
                .anisotropy = 2_meV},
                Classical::Direction::unit_z()};
            const magnetic::MagneticField external{2_T};
            const auto field{physics::equation::magnetism::zeeman_energy(
                physics::constant::bohr_magneton, 2_T)};
            microstate::Spins<spin::Heisenberg> state{specification()};
            const auto before{h.energy(state, external)};
            const auto expected{-(Energy{2_meV} + field) * static_cast<double>(state.size())};
            ut::expect(std::abs(((before - expected) / Energy{1_meV}).value()) < 1.e-9);
            ut::expect(std::abs(((h.energy_change(state, 0, spin::Heisenberg::unit_x(), external) - 2_meV - field)
                / Energy{1_meV}).value()) < 1.e-12);
            microstate::Spins<spin::Ising> ising{specification()};
            ut::expect(std::abs(((h.energy_change(ising, 0, -1, external) - 2.*field)
                / Energy{1_meV}).value()) < 1.e-12);
            microstate::Spins<spin::XY> xy{specification()};
            ut::expect(h.energy_change(xy, 0, spin::XY::unit_y(), external) == Energy{});
            const Classical easy_plane{Classical::Parameters{
                .anisotropy = -2_meV}};
            ut::expect(easy_plane.energy_change(state, 0, spin::Heisenberg::unit_x()) == -2_meV);
        };

        "bulk DMI favors a definite chirality and vanishes for collinear spins"_test = [] {
            const lattice::Specification chain{
                .unit_cell = lattice::UnitCell::conventional<lattice::Bravais::cP>(400_pm),
                .scale = lattice::Parameters{400_pm, 400_pm, 800_pm}
            };
            microstate::Spins<spin::XY> state{chain};
            const Classical h{Classical::Parameters{.dmi = 2_meV}};
            ut::expect(state.size() == std::size_t{2});
            if (state.size() != 2) return;
            ut::expect(state.geometry().neighbor_count(0) == 1u);
            const auto lower = state.geometry().position(0).z() < state.geometry().position(1).z() ? Index{0} : Index{1};
            const auto upper = Index{1} - lower;
            ut::expect(h.energy(state) == Energy{});
            const auto delta{h.energy_change(state, upper, spin::XY::unit_y())};
            ut::expect(std::abs(((delta + 2_meV) / Energy{1_meV}).value()) < 1.e-12);
            state.set_spin(upper, spin::XY::unit_y());
            ut::expect(std::abs(((h.energy(state) + 2_meV) / Energy{1_meV}).value()) < 1.e-12);
            ut::expect(std::abs(((h.energy_change(state, lower, spin::XY{-1., 0.}) - 4_meV)
                / Energy{1_meV}).value()) < 1.e-12);
            microstate::Spins<spin::Ising> ising{chain};
            ut::expect(h.energy(ising) == Energy{});
            ut::expect(h.energy_change(ising, 0, -1) == Energy{});
        };

        "extended Hamiltonian rejects invalid parameters and axes"_test = [] {
            const auto infinity = std::numeric_limits<double>::infinity();
            ut::expect(ut::throws<std::invalid_argument>([&] {
                Classical h{Classical::Parameters{.anisotropy = Energy{infinity}}};
            }));
            ut::expect(ut::throws<std::invalid_argument>([&] {
                Classical h{Classical::Parameters{.dmi = Energy{infinity}}};
            }));
            ut::expect(ut::throws<std::invalid_argument>([&] {
                magnetic::MagneticField field{physics::quantity::MagneticFluxDensity{infinity}};
            }));
            ut::expect(ut::throws<std::invalid_argument>([] {
                Classical h{Classical::Parameters{}, Classical::Direction{}};
            }));
            static_assert(std::derived_from<Classical::Parameters, Exchange::Parameters>);
            static_assert(std::is_aggregate_v<Classical::Parameters>);
            static_assert(magnetic::energy_parameter::classical::chiral.exchange ==
                magnetic::energy_parameter::exchange::ferromagnetic.exchange);
        };

        "magnetic defaults are zero and energy parameters are configurable"_test = [] {
            const magnetic::model::Ising ising{};
            const magnetic::model::XY xy{};
            const magnetic::model::Heisenberg heisenberg{};
            ut::expect(ising.temperature() == 300_K);
            ut::expect(xy.temperature() == 300_K);
            ut::expect(heisenberg.temperature() == 300_K);
            ut::expect(ising.hamiltonian().coupling() == Energy{});
            ut::expect(xy.hamiltonian().coupling() == Energy{});
            ut::expect(heisenberg.hamiltonian().parameters().exchange == Energy{});
            const magnetic::model::Heisenberg custom{
                100_K, Exchange{Exchange::Parameters{.exchange = -20_meV}}};
            ut::expect(custom.temperature() == 100_K);
            ut::expect(custom.hamiltonian().coupling() == -20_meV);
            const magnetic::model::Ising zero{0_K, Exchange{Exchange::Parameters{.exchange = Energy{}}}};
            ut::expect(zero.hamiltonian().coupling() == Energy{});
            ut::expect(zero.temperature() == 0_K);
        };

        "named parameter sets and setters configure the same Hamiltonian as construction"_test = [] {
            const auto parameters = magnetic::energy_parameter::classical::chiral;
            using Model = magnetic::Model<spin::Heisenberg, Classical>;
            const magnetic::MagneticField field{1_T, {1., 0., 0.}};
            const Classical expected{parameters, {0., 1., 0.}};
            Model actual{300_K};
            microstate::Spins<spin::Heisenberg> state{specification()};
            simulation::RNG rng{simulation::Seed{1,2,3,4,5,6,7,8}};
            state.fill(rng);
            ut::expect(actual.energy(state) == Energy{});
            actual.hamiltonian().set(parameters).set_anisotropy({0., 1., 0.});
            actual.set(field);
            ut::expect(actual.energy(state) == expected.energy(state, field));
            ut::expect(actual.energy_change(state, {0, spin::Heisenberg::unit_x()}) ==
                expected.energy_change(state, 0, spin::Heisenberg::unit_x(), field));
            actual.set_magnetic_field(2_T);
            ut::expect(actual.magnetic_field().strength() == 2_T);
            ut::expect(actual.magnetic_field().direction() == field.direction());
            const auto before = actual.energy(state);
            ut::expect(ut::throws<std::invalid_argument>([&] {
                actual.hamiltonian().set(Classical::Parameters{Exchange::Parameters{.exchange =
                    Energy{std::numeric_limits<double>::infinity()}}});
            }));
            ut::expect(actual.energy(state) == before);
            actual.hamiltonian().set(Classical::Parameters{});
            actual.set_magnetic_field(0_T);
            ut::expect(actual.energy(state) == Energy{});
            magnetic::model::Heisenberg exchange{};
            exchange.hamiltonian().set(magnetic::energy_parameter::exchange::antiferromagnetic);
            ut::expect(exchange.hamiltonian().coupling() == -10_meV);
        };

        "external magnetic fields vary independently of intrinsic interactions and moment"_test = [] {
            using Model = magnetic::Model<spin::Heisenberg, Classical>;
            Model model{100_K};
            model.set_magnetic_field(1_T);
            const auto moment{2. * physics::constant::bohr_magneton};
            Model::Microstate state{specification()};
            state.set_magnetic_moment(moment);
            const auto coefficient = physics::equation::magnetism::zeeman_energy(
                physics::constant::bohr_magneton, 2_T);
            ut::expect(model.hamiltonian().energy(state) == Energy{});
            const auto expected = -coefficient * static_cast<double>(state.size());
            ut::expect(std::abs(((model.energy(state) - expected) / Energy{1_meV}).value()) < 1.e-9);
            auto reverse = model;
            reverse.set_magnetic_field(-1_T);
            ut::expect(std::abs(((reverse.energy(state) + model.energy(state)) / Energy{1_meV}).value()) < 1.e-9);
            ut::expect(model.magnetic_field().strength() == 1_T);
            ut::expect(state.magnetic_moment() == moment);
            Model::Microstate nonmagnetic{state.shared_geometry()};
            nonmagnetic.set_magnetic_moment({});
            ut::expect(model.energy(nonmagnetic) == Energy{});
            ut::expect(model.energy_change(nonmagnetic, {0, spin::Heisenberg::unit_x()}) == Energy{});
            ut::expect(std::abs(((model.energy_change(state, {0, spin::Heisenberg::unit_x()}) - coefficient)
                / Energy{1_meV}).value()) < 1.e-12);
            ut::expect(reverse.temperature() == model.temperature());
            ut::expect(ut::throws<std::invalid_argument>([] {
                magnetic::MagneticField invalid{1_T, {}};
            }));
            ut::expect(ut::throws<std::invalid_argument>([&] {
                state.set_magnetic_moment(-physics::constant::bohr_magneton);
            }));
        };

        "study setup and plan factories support all spin representations"_test = [] {
            check_study_factories<magnetic::model::Ising>();
            check_study_factories<magnetic::model::XY>();
            check_study_factories<magnetic::model::Heisenberg>();
        };

        "Hamiltonians can be substituted independently of the spin proposal mechanism"_test = [] {
            using Model = magnetic::Model<spin::Ising, LocalField>;
            using Simulation = metropolis::Simulation<Model>;
            static_assert(metropolis::IsModel<Model>);
            Model model{0_K, LocalField{-10_meV}};
            Model::Microstate state{specification()};
            const auto before{model.energy(state)};
            const Model::Proposal flip{0, -1};
            const auto delta{model.energy_change(state, flip)};
            ut::expect(delta == -20_meV);
            ut::expect(model.hamiltonian().field == -10_meV);
            model.execute(state, flip);
            ut::expect(std::abs((model.energy(state) - before - delta).value() / delta.value()) < 1.e-9);

            Simulation::Setup setup;
            setup.geometry.emplace(specification());
            setup.seed = simulation::Seed{1,2,3,4,5,6,7,8};
            setup.model = model;
            setup.initialize = [](lattice::SharedGeometry geometry, simulation::RNG&) {
                return Model::Microstate{std::move(geometry)};
            };
            Simulation sim{setup};
            const auto initial{sim.model().energy(sim.microstate())};
            Simulation::AnalysisPlan plan;
            plan.add<simulation::limit::Attempts>().set_limit(100);
            ut::expect(sim.run(plan) == simulation::Status::analysed);
            ut::expect(sim.attempts() == simulation::Step{100});
            ut::expect(sim.step() > 0u);
            ut::expect(sim.model().energy(sim.microstate()) < initial);
        };

        "exchange coupling and model temperature are validated separately"_test = [] {
            ut::expect(ut::throws<std::invalid_argument>([] {
                Exchange exchange{Exchange::Parameters{.exchange = Energy{std::numeric_limits<double>::infinity()}}};
            }));
            ut::expect(ut::throws<std::domain_error>([] {
                using Model = magnetic::Model<spin::Ising>;
                Model model{physics::quantity::AbsoluteTemperature{-1.}, Exchange{magnetic::energy_parameter::exchange::ferromagnetic}};
                magnetic::Simulation<Model> simulation{magnetic::setup::aligned(model, specification())};
            }));
        };
        "aligned exchange energy counts each graph bond once"_test = [] {
            check_aligned<spin::Ising>();
            check_aligned<spin::XY>();
            check_aligned<spin::Heisenberg>();
        };

        "Ising spin flip has the analytical energy cost"_test = [] {
            magnetic::Model<spin::Ising> model{300_K, Exchange{magnetic::energy_parameter::exchange::ferromagnetic}};
            microstate::Spins<spin::Ising> state{specification()};
            const auto neighbors{state.geometry().neighbor_count(0)};
            const auto delta{model.energy_change(state, {0, -1})};
            ut::expect(std::abs(delta.value() / model.hamiltonian().coupling().value() - 2. * neighbors) < 1.e-12);
        };

        "local exchange energy equals the full energy difference"_test = [] {
            check_local_energy<spin::Ising>();
            check_local_energy<spin::XY>();
            check_local_energy<spin::Heisenberg>();
        };

        "all spin representations run reproducibly with Metropolis"_test = [] {
            check_run<spin::Ising>();
            check_run<spin::XY>();
            check_run<spin::Heisenberg>();
        };
    };
}

#include "magnetism/model.h"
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
    namespace magnetic = studies::magnetism;
    using Energy = physics::quantity::Energy;
    using Index = lattice::Index;
    using Exchange = magnetic::hamiltonian::Exchange;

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
        for (auto exchange : {Energy{0.01_eV}, Energy{-0.01_eV}})
        {
            Model model{Exchange{magnetic::EnergyParameter{.exchange = exchange}}, 300_K};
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
            const Model model{Exchange{}, 300_K};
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
        setup.model = Model{Exchange{}, 300_K};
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
        const Model_ model{Exchange{}, 300_K};
        auto aligned = magnetic::setups::aligned(model, magnetic::setups::fcc(1200_pm));
        auto random = magnetic::setups::random(model, magnetic::setups::fcc(1200_pm));
        random.seed = simulation::Seed{1,2,3,4,5,6,7,8};
        Sim ordered{aligned}, disordered{random}, reference{random};
        ut::expect(ordered.microstate().size() > 0u);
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

        auto basic = magnetic::analysis::plans::basic<Model_>({});
        ut::expect(basic.size() == std::size_t{3});
        auto statistics = magnetic::analysis::plans::statistics<Model_>({});
        ut::expect(statistics.size() == std::size_t{4});
        ut::expect(statistics.template find<metropolis::Energy>() != nullptr);
        ut::expect(statistics.template find<metropolis::Acceptance>() != nullptr);
        ut::expect(statistics.template find<magnetic::Magnetization>() != nullptr);
        statistics.template add<simulation::limit::Attempts>().set_limit(10);
        ut::expect(disordered.run(statistics) == simulation::Status::analysed);
        ut::expect(disordered.attempts() == simulation::Step{10});
    }

    ut::suite<"magnetism.model"> tests = [] {
        "magnetic defaults are physical and energy parameters are configurable"_test = [] {
            const magnetic::mode::Ising ising{};
            const magnetic::mode::XY xy{};
            const magnetic::mode::Heisenberg heisenberg{};
            ut::expect(ising.temperature() == 300_K);
            ut::expect(xy.temperature() == 300_K);
            ut::expect(heisenberg.temperature() == 300_K);
            ut::expect(ising.hamiltonian().coupling() == 0.01_eV);
            ut::expect(xy.hamiltonian().coupling() == 0.01_eV);
            ut::expect(heisenberg.hamiltonian().parameters().exchange == 0.01_eV);
            const magnetic::mode::Heisenberg custom{
                Exchange{magnetic::EnergyParameter{.exchange = -0.02_eV}}, 100_K};
            ut::expect(custom.temperature() == 100_K);
            ut::expect(custom.hamiltonian().coupling() == -0.02_eV);
            const magnetic::mode::Ising zero{Exchange{magnetic::EnergyParameter{.exchange = Energy{}}}, 0_K};
            ut::expect(zero.hamiltonian().coupling() == Energy{});
            ut::expect(zero.temperature() == 0_K);
        };

        "study setup and plan factories support all spin representations"_test = [] {
            check_study_factories<magnetic::mode::Ising>();
            check_study_factories<magnetic::mode::XY>();
            check_study_factories<magnetic::mode::Heisenberg>();
        };

        "Hamiltonians can be substituted independently of the spin proposal mechanism"_test = [] {
            using Model = magnetic::Model<spin::Ising, LocalField>;
            using Simulation = metropolis::Simulation<Model>;
            static_assert(metropolis::IsModel<Model>);
            Model model{LocalField{-0.01_eV}, 0_K};
            Model::Microstate state{specification()};
            const auto before{model.energy(state)};
            const Model::Proposal flip{0, -1};
            const auto delta{model.energy_change(state, flip)};
            ut::expect(delta == -0.02_eV);
            ut::expect(model.hamiltonian().field == -0.01_eV);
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
                Exchange exchange{magnetic::EnergyParameter{.exchange = Energy{std::numeric_limits<double>::infinity()}}};
            }));
            ut::expect(ut::throws<std::invalid_argument>([] {
                magnetic::Model<spin::Ising> model{Exchange{}, physics::quantity::AbsoluteTemperature{-1.}};
            }));
        };
        "aligned exchange energy counts each graph bond once"_test = [] {
            check_aligned<spin::Ising>();
            check_aligned<spin::XY>();
            check_aligned<spin::Heisenberg>();
        };

        "Ising spin flip has the analytical energy cost"_test = [] {
            magnetic::Model<spin::Ising> model{Exchange{}, 300_K};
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

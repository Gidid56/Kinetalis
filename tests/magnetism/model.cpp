#include "magnetism/model.h"
#include "metropolis/simulation.h"
#include "simulation/limit.h"
#include <boost/ut.hpp>
#include <cmath>
#include <limits>

namespace ut = boost::ut;
using namespace boost::ut::literals;
using namespace physics::unit::literals;

namespace
{
    namespace spin = microstate::spin;
    namespace magnetic = studies::magnetism;
    using Energy = physics::quantity::Energy;
    using Index = lattice::Index;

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
            Model model{exchange, 300_K};
            for (unsigned i{}; i < 50; ++i)
            {
                auto const before{model.energy(state)};
                const auto proposal{model.propose(state, rng)};
                const auto delta{model.energy_change(state, proposal)};
                ut::expect(model.energy(state) == before);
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
            const Model model{0.01_eV, 300_K};
            double bonds{};
            for (auto site : state.geometry().sites())
                bonds += static_cast<double>(state.geometry().neighbor_count(site.index())) / 2.;
            ut::expect(std::abs(model.energy(state).value() / model.exchange().value() + bonds) < 1.e-9);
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
        setup.model = Model{0.01_eV, 300_K};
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

    ut::suite<"magnetism.model"> tests = [] {
        "aligned exchange energy counts each graph bond once"_test = [] {
            check_aligned<spin::Ising>();
            check_aligned<spin::XY>();
            check_aligned<spin::Heisenberg>();
        };

        "Ising spin flip has the analytical energy cost"_test = [] {
            magnetic::Model<spin::Ising> model{0.01_eV, 300_K};
            microstate::Spins<spin::Ising> state{specification()};
            const auto neighbors{state.geometry().neighbor_count(0)};
            const auto delta{model.energy_change(state, {0, -1})};
            ut::expect(std::abs(delta.value() / model.exchange().value() - 2. * neighbors) < 1.e-12);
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

#include "magnetism/magnetization.h"
#include "magnetism/model.h"
#include "metropolis/simulation.h"
#include "metropolis/energy.h"
#include "simulation/limit.h"
#include <boost/ut.hpp>
#include <cmath>
#include <filesystem>
#include <sstream>
#include <stop_token>
#include <string>
#include <vector>

namespace ut = boost::ut;
using namespace boost::ut::literals;
using namespace physics::unit::literals;

namespace
{
    namespace magnetic = studies::magnetism;
    namespace spin = microstate::spin;
    using Step = simulation::Step;

    template <spin::IsValue Value_>
    using Simulation = metropolis::Simulation<magnetic::Model<Value_>>;

    template <spin::IsValue Value_>
    typename Simulation<Value_>::Setup setup(bool random, physics::quantity::Energy coupling,
        physics::quantity::AbsoluteTemperature temperature)
    {
        using Sim = Simulation<Value_>;
        typename Sim::Setup result;
        result.model = typename Sim::Model{magnetic::hamiltonian::Exchange{magnetic::EnergyParameter{.exchange = coupling}}, temperature};
        result.seed = simulation::Seed{1,2,3,4,5,6,7,8};
        result.geometry.emplace(lattice::Specification{
            .unit_cell = lattice::UnitCell::conventional<lattice::Bravais::cF>(400_pm),
            .scale = lattice::Parameters::all(1200_pm)
        });
        result.initialize = [random](lattice::SharedGeometry geometry, simulation::RNG& rng) {
            typename Sim::Microstate state{std::move(geometry)};
            if (random) state.fill(rng);
            return state;
        };
        return result;
    }

    template <class Sim_>
    void check(magnetic::Magnetization<Sim_> const& observer, Sim_ const& sim)
    {
        using Value = typename Sim_::Microstate::Value;
        using Total = typename magnetic::Magnetization<Sim_>::Total;
        Total sum{};
        // Independent reference: directly accumulate stored components in double.
        for (auto const& value : sim.microstate().spins())
        {
            if constexpr (std::same_as<Value, spin::Ising>)
                sum += physics::Factor{static_cast<double>(value)};
            else
                for (std::size_t i{}; i < Value::size(); ++i)
                    sum[i] += physics::Factor{static_cast<double>(value[i].value())};
        }
        const auto expected{sum / static_cast<double>(sim.microstate().size())};
        const auto mean{observer.mean()};
        const auto total{observer.total()};
        const auto count{static_cast<double>(sim.microstate().size())};
        if constexpr (std::same_as<typename Sim_::Microstate::Value, spin::Ising>)
        {
            ut::expect(mean == expected);
            ut::expect(std::abs((total - expected * count).value()) < 1.e-9);
            ut::expect(observer.mean_magnitude() == physics::abs(expected));
        }
        else
        {
            ut::expect((mean - expected).norm().value() < 1.e-12);
            ut::expect((total - expected * count).norm().value() < 1.e-9);
            ut::expect(std::abs(observer.mean_magnitude().value() - expected.norm().value()) < 1.e-12);
        }
    }

    template <class Sim_>
    void check_energy(metropolis::Energy<Sim_> const& observer, Sim_ const& sim)
    {
        const auto expected{sim.model().energy(sim.microstate())};
        const auto scale{std::abs(sim.model().hamiltonian().coupling().value())};
        ut::expect(std::abs((observer.total() - expected).value()) / scale < 1.e-8);
        ut::expect(std::abs((observer.mean() - expected / static_cast<double>(sim.microstate().size())).value()) / scale < 1.e-10);
    }

    template <spin::IsValue Value_>
    void check_trajectory()
    {
        using Sim = Simulation<Value_>;
        using Observer = magnetic::Magnetization<Sim>;
        Sim sim{setup<Value_>(true, 0.01_eV, 300_K)};
        typename Sim::AnalysisPlan plan;
        auto& observer = plan.template add<magnetic::Magnetization>().set_resolution({1, 1.0});
        auto& energy = plan.template add<metropolis::Energy>().set_resolution({1, 1.0});
        plan.template add<simulation::limit::Attempts>().set_limit(300);
        std::size_t snapshots{};
        std::stop_source stop;
        plan.set_snapshot_consumer([&](auto const& source, Sim const& current) {
            if (&source != &observer) return;
            check(observer, current);
            check_energy(energy, current);
            ++snapshots;
            if (current.attempts() == 100) stop.request_stop();
        });
        static_assert(simulation::IsObserverFor<Observer, Sim>);
        ut::expect(sim.run(plan, stop.get_token()) == simulation::Status::paused);
        ut::expect(sim.attempts() == Step{100});
        check(observer, sim);
        check_energy(energy, sim);
        ut::expect(sim.run(plan) == simulation::Status::analysed);
        ut::expect(sim.attempts() == Step{300});
        ut::expect(snapshots == std::size_t{301});
        ut::expect(sim.step() > 0u and sim.rejections() > 0u);
        check(observer, sim);
        check_energy(energy, sim);

        // New sessions initialize from the current state, not the original setup.
        typename Sim::AnalysisPlan next;
        auto& fresh = next.template add<magnetic::Magnetization>().set_resolution({3, 1.0});
        auto& fresh_energy = next.template add<metropolis::Energy>().set_resolution({3, 1.0});
        next.template add<simulation::limit::Attempts>().set_limit(310);
        next.set_snapshot_consumer([&](auto const& source, Sim const& current) {
            if (&source != &fresh) return;
            check(fresh, current);
            check_energy(fresh_energy, current);
        });
        ut::expect(sim.run(next) == simulation::Status::analysed);
        check(fresh, sim);
        check_energy(fresh_energy, sim);
    }

    ut::suite<"magnetism.magnetization"> tests = [] {
        "incremental magnetization and energy agree with full scans on every attempted move"_test = [] {
            check_trajectory<spin::Ising>();
            check_trajectory<spin::XY>();
            check_trajectory<spin::Heisenberg>();
        };

        "rejected moves leave magnetization and energy unchanged but publish snapshots"_test = [] {
            using Sim = Simulation<spin::Ising>;
            Sim sim{setup<spin::Ising>(false, 0.01_eV, 0_K)};
            Sim::AnalysisPlan plan;
            auto& observer = plan.add<magnetic::Magnetization>().set_resolution({2, 1.0});
            auto& energy = plan.add<metropolis::Energy>().set_resolution({2, 1.0});
            const auto initial_energy{sim.model().energy(sim.microstate())};
            plan.add<simulation::limit::Attempts>().set_limit(5);
            std::vector<Step> attempts;
            plan.set_snapshot_consumer([&](auto const& source, Sim const& current) {
                if (&source != &observer) return;
                check(observer, current);
                ut::expect(energy.total() == initial_energy);
                ut::expect(observer.mean() == 1.);
                attempts.push_back(current.attempts());
            });
            ut::expect(sim.run(plan) == simulation::Status::analysed);
            ut::expect(sim.step() == Step{0});
            ut::expect(attempts == std::vector<Step>{0,2,4,5});
        };

        "magnetization exports total components and normalized scientific plots"_test = [] {
            const auto root{utility::file::create_unique_directory(
                std::filesystem::temp_directory_path(), "kinetalis_magnetization_test")};
            struct Cleanup
            {
                std::filesystem::path path;
                ~Cleanup() { std::error_code error; std::filesystem::remove_all(path, error); }
            } cleanup{root};

            using Sim = Simulation<spin::XY>;
            Sim sim{setup<spin::XY>(false, 0.01_eV, 0_K)};
            Sim::AnalysisPlan plan;
            auto& observer = plan.add<magnetic::Magnetization>(root).set_resolution({1, 1.0});
            plan.add<simulation::limit::Attempts>().set_limit(0);
            ut::expect(sim.run(plan) == simulation::Status::analysed);
            auto input{utility::file::wait_for_read(root / "magnetization.csv")};
            std::string header, line;
            std::getline(input, header);
            std::getline(input, line);
            ut::expect(header == "key:attempt,sweeps,total_x,total_y,total_z,mean_magnitude");
            ut::expect(line == std::format("0,0,{},0,0,1", sim.microstate().size()));

            simulation::Observables data;
            observer.describe(data);
            ut::expect(data.plots.size() == std::size_t{1});
            auto const& plot = data.plots.front();
            ut::expect(plot.default_coordinate == simulation::observable::Coordinate::sweeps);
            ut::expect(plot.curves.size() == std::size_t{3});
            ut::expect(plot.curves[0].y == std::vector<double>{1.});
            ut::expect(plot.curves[1].y == std::vector<double>{0.});
            ut::expect(plot.curves[2].y == std::vector<double>{1.});
        };
    };
}

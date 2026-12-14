#include "metropolis/simulation.h"
#include "metropolis/energy.h"
#include "metropolis/acceptance.h"
#include "microstate/spin/spins.h"
#include "microstate/recorder.h"
#include "simulation/limit.h"
#include "simulation/performance.h"
#include <boost/ut.hpp>
#include <cmath>
#include <filesystem>
#include <limits>
#include <stop_token>
#include <vector>

namespace ut = boost::ut;
using namespace boost::ut::literals;
using namespace physics::unit::literals;

namespace
{
    using Step = simulation::Step;
    using Energy = physics::quantity::Energy;
    using Temperature = physics::quantity::AbsoluteTemperature;

    // Deterministic symmetric flip proposals; the prescribed energy difference
    // isolates the acceptance rule from the physical model.
    struct TestModel
    {
        using Microstate = microstate::Spins<microstate::spin::Ising>;
        using Proposal = lattice::Index;
        Energy delta{};
        Temperature t{300_K};

        Proposal propose(Microstate const&, simulation::RNG&) const { return 0; }
        Energy energy_change(Microstate const&, Proposal) const { return delta; }
        void execute(Microstate& state, Proposal index) const
        {
            state.set_spin(index, static_cast<Microstate::Value>(-state.spin(index)));
        }
        Temperature temperature() const { return t; }
    };

    static_assert(metropolis::IsModel<TestModel>);
    using Simulation = metropolis::Simulation<TestModel>;
    using Plan = Simulation::AnalysisPlan;
    constexpr simulation::Seed seed{1, 2, 3, 4, 5, 6, 7, 8};

    Simulation::Setup setup(Energy delta, Temperature temperature)
    {
        Simulation::Setup result;
        result.model = TestModel{delta, temperature};
        result.seed = seed;
        result.geometry.emplace(lattice::Specification{
            .unit_cell = lattice::UnitCell::conventional<lattice::Bravais::cF>(400_pm),
            .scale = lattice::Parameters::all(1200_pm)
        });
        result.initialize = [](lattice::SharedGeometry geometry, simulation::RNG&) {
            return TestModel::Microstate{std::move(geometry)};
        };
        return result;
    }

    struct Probe : simulation::Observer<Simulation>
    {
        std::stop_source* stop{};
        std::vector<Step> samples;
        std::vector<int> values;
        unsigned starts{}, finishes{};
        std::string_view name() const override { return "probe"; }
        void initialize(Simulation const&) override { ++starts; }
        void snapshot(Simulation const& sim) override
        {
            samples.push_back(sim.attempts());
            values.push_back(sim.microstate().spin(0));
            if (stop and sim.attempts() == 2) stop->request_stop();
        }
        void finalize(Simulation const&) override { ++finishes; }
    };

    struct EventProbe : metropolis::Observer<Simulation>
    {
        std::vector<int> old_values;
        std::vector<double> energy_changes;
        std::string_view name() const override { return "events"; }
        bool observes_snapshots() const override { return false; }
        void observe_accepted(TestModel::Microstate const& state, TestModel::Proposal const& proposal,
            Energy delta) override
        {
            old_values.push_back(state.spin(proposal));
            energy_changes.push_back(delta.value());
        }
    };

    struct EnergyModel : TestModel
    {
        mutable unsigned full_evaluations{};

        Energy energy(Microstate const& state) const
        {
            ++full_evaluations;
            return physics::quantity::Energy{0.5_eV} * static_cast<double>(state.spin(0));
        }

        Energy energy_change(Microstate const& state, Proposal) const
        {
            return physics::quantity::Energy{-1_eV} * static_cast<double>(state.spin(0));
        }
    };

    ut::suite<"metropolis.simulation"> tests = [] {
        "acceptance measures intervals and session totals across pause and resume"_test = [] {
            const Energy delta{0.025_eV};
            const Temperature temperature{300_K};
            Simulation sim{setup(delta, temperature)};
            Simulation reference{setup(delta, temperature)};
            Plan plan, other;
            auto& acceptance = plan.add<metropolis::Acceptance>().set_resolution({7, 1.0});
            plan.add<simulation::limit::Attempts>().set_limit(24);
            other.add<simulation::limit::Attempts>().set_limit(24);
            std::stop_source stop;
            Step previous_step{}, previous_attempt{};
            std::vector<Step> snapshots;
            plan.set_snapshot_consumer([&](auto const&, Simulation const& current) {
                const auto attempts{current.attempts()};
                const auto step{current.step()};
                if (attempts == 0)
                {
                    ut::expect(not acceptance.interval().has_value());
                    ut::expect(not acceptance.cumulative().has_value());
                }
                else
                {
                    ut::expect(acceptance.interval().value() ==
                        static_cast<double>(step - previous_step) / (attempts - previous_attempt));
                    ut::expect(acceptance.cumulative().value() ==
                        static_cast<double>(step) / attempts);
                }
                previous_step = step;
                previous_attempt = attempts;
                snapshots.push_back(attempts);
                if (attempts == 14) stop.request_stop();
            });
            ut::expect(sim.run(plan, stop.get_token()) == simulation::Status::paused);
            ut::expect(sim.attempts() == Step{14});
            ut::expect(sim.run(plan) == simulation::Status::analysed);
            ut::expect(snapshots == std::vector<Step>{0, 7, 14, 21, 24});
            ut::expect(reference.run(other) == simulation::Status::analysed);
            ut::expect(sim.rng().state() == reference.rng().state());
            ut::expect(sim.step() == reference.step());

            const auto start_step{sim.step()};
            const auto start_attempt{sim.attempts()};
            Plan next;
            auto& fresh = next.add<metropolis::Acceptance>().set_resolution({5, 1.0});
            next.add<simulation::limit::Attempts>().set_limit(29);
            next.set_snapshot_consumer([&](auto const&, Simulation const& current) {
                if (current.attempts() == start_attempt)
                {
                    ut::expect(not fresh.interval().has_value());
                    ut::expect(not fresh.cumulative().has_value());
                }
                else
                {
                    const auto expected{static_cast<double>(current.step() - start_step) /
                        (current.attempts() - start_attempt)};
                    ut::expect(fresh.interval().value() == expected);
                    ut::expect(fresh.cumulative().value() == expected);
                }
            });
            ut::expect(sim.run(next) == simulation::Status::analysed);
        };

        "acceptance handles all accepted and all rejected trajectories"_test = [] {
            for (const bool accepted : {false, true})
            {
                Simulation sim{setup(accepted ? Energy{} : Energy{1_eV}, 0_K)};
                Plan plan;
                auto& observer = plan.add<metropolis::Acceptance>().set_resolution({2, 1.0});
                plan.add<simulation::limit::Attempts>().set_limit(5);
                plan.set_snapshot_consumer([&](auto const&, Simulation const& current) {
                    if (current.attempts() == 0) return;
                    ut::expect(observer.interval().value() == static_cast<double>(accepted));
                    ut::expect(observer.cumulative().value() == static_cast<double>(accepted));
                });
                ut::expect(sim.run(plan) == simulation::Status::analysed);
            }
        };

        "acceptance exports fractions and scientific observables"_test = [] {
            const auto root{utility::file::create_unique_directory(
                std::filesystem::temp_directory_path(), "kinetalis_acceptance_test")};
            struct Cleanup
            {
                std::filesystem::path path;
                ~Cleanup() { std::error_code error; std::filesystem::remove_all(path, error); }
            } cleanup{root};

            Simulation sim{setup(Energy{}, 0_K)};
            Plan plan;
            auto& observer = plan.add<metropolis::Acceptance>(root).set_resolution({1, 1.0});
            plan.add<simulation::limit::Attempts>().set_limit(1);
            plan.set_snapshot_consumer([&](auto const&, Simulation const& current) {
                simulation::Observables data;
                observer.describe(data);
                auto const& plot = data.plots.front();
                ut::expect(plot.default_coordinate == simulation::observable::Coordinate::sweeps);
                ut::expect(plot.curves.size() == std::size_t{2});
                for (auto const& curve : plot.curves)
                    if (current.attempts() == 0)
                        ut::expect(std::isnan(curve.y.front()));
                    else
                        ut::expect(curve.y.front() == 1.);
            });
            ut::expect(sim.run(plan) == simulation::Status::analysed);
            auto input{utility::file::wait_for_read(root / "acceptance.csv")};
            std::string line;
            std::getline(input, line);
            ut::expect(line == "key:attempt,sweeps,interval_acceptance,cumulative_acceptance");
            std::getline(input, line);
            ut::expect(line == "0,0,nan,nan");
            std::getline(input, line);
            ut::expect(line == std::format("1,{},1,1", sim.sweeps()));
            ut::expect(not static_cast<bool>(std::getline(input, line)));
        };


        "energy observer evaluates once per session and accumulates accepted deltas"_test = [] {
            using Sim = metropolis::Simulation<EnergyModel>;
            auto base_setup{setup(Energy{}, 0_K)};
            Sim::Setup config;
            config.geometry.emplace(*base_setup.geometry);
            config.initialize = base_setup.initialize;
            config.seed = base_setup.seed;
            config.model.t = 0_K;
            Sim sim{config};
            auto const root{utility::file::create_unique_directory(
                std::filesystem::temp_directory_path(), "kinetalis_energy_test")};
            struct Cleanup
            {
                std::filesystem::path path;
                ~Cleanup() { std::error_code error; std::filesystem::remove_all(path, error); }
            } cleanup{root};
            Sim::AnalysisPlan plan;
            auto& energy = plan.add<metropolis::Energy>(root).set_resolution({1, 1.0});
            plan.add<simulation::limit::Attempts>().set_limit(3);
            std::size_t samples{};
            plan.set_snapshot_consumer([&](auto const&, Sim const& current) {
                const auto expected = current.attempts() == 0 ? Energy{0.5_eV} : Energy{-0.5_eV};
                ut::expect(energy.total() == expected);
                ut::expect(energy.mean() == expected / static_cast<double>(current.microstate().size()));
                ++samples;
            });
            ut::expect(sim.run(plan) == simulation::Status::analysed);
            ut::expect(sim.step() == Step{1});
            ut::expect(sim.rejections() == Step{2});
            ut::expect(samples == std::size_t{4});
            ut::expect(sim.model().full_evaluations == 1u);

            auto input{utility::file::wait_for_read(root / "energy.csv")};
            std::string header;
            std::getline(input, header);
            ut::expect(header == "key:attempt,sweeps,total_energy/eV,energy_per_site/eV");
            simulation::Observables data;
            energy.describe(data);
            ut::expect(data.plots.size() == std::size_t{1});
            ut::expect(data.plots.front().default_coordinate == simulation::observable::Coordinate::sweeps);
            ut::expect(std::abs(data.plots.front().curves.front().y.front() +
                0.5 / static_cast<double>(sim.microstate().size())) < 1.e-12);

            Sim::AnalysisPlan next;
            auto& fresh = next.add<metropolis::Energy>();
            next.add<simulation::limit::Attempts>().set_limit(4);
            ut::expect(sim.run(next) == simulation::Status::analysed);
            ut::expect(fresh.total() == Energy{-0.5_eV});
            ut::expect(sim.model().full_evaluations == 2u);
        };

        "accepted event subscribers see the old state and do not receive rejections"_test = [] {
            Simulation sim{setup(0.025_eV, 300_K)};
            Simulation reference{setup(0.025_eV, 300_K)};
            Plan plan, other;
            auto& probe = plan.add<EventProbe>();
            plan.add<simulation::limit::Attempts>().set_limit(100);
            other.add<simulation::limit::Attempts>().set_limit(100);
            ut::expect(sim.run(plan) == simulation::Status::analysed);
            ut::expect(reference.run(other) == simulation::Status::analysed);
            ut::expect(sim.step() > 0u and sim.rejections() > 0u);
            ut::expect(probe.old_values.size() == sim.step());
            ut::expect(probe.energy_changes.size() == sim.step());
            for (std::size_t i{}; i < probe.old_values.size(); ++i)
            {
                ut::expect(probe.old_values[i] == (i % 2 == 0 ? 1 : -1));
                ut::expect(probe.energy_changes[i] == physics::quantity::Energy{0.025_eV}.value());
            }
            ut::expect(sim.rng().state() == reference.rng().state());
            ut::expect(sim.step() == reference.step());
            ut::expect(sim.microstate().spin(0) == reference.microstate().spin(0));
        };

        "rejections retain state and advance the sampling coordinate"_test = [] {
            Simulation sim{setup(1_eV, 0_K)};
            Plan plan;
            auto& probe = plan.add<Probe>().set_resolution({2, 1.0});
            plan.add<simulation::limit::Attempts>().set_limit(5);
            ut::expect(sim.run(plan) == simulation::Status::analysed);
            ut::expect(sim.step() == Step{0});
            ut::expect(sim.attempts() == Step{5});
            ut::expect(sim.sampling_step() == Step{5});
            ut::expect(sim.rejections() == Step{5});
            ut::expect(sim.sweeps() == 5. / static_cast<double>(sim.microstate().size()));
            ut::expect(probe.samples == std::vector<Step>{0, 2, 4, 5});
            ut::expect(probe.values == std::vector<int>{1, 1, 1, 1});
        };

        "zero and negative energy differences are accepted without random draws"_test = [] {
            for (auto delta : {Energy{}, Energy{-1_eV}})
            {
                Simulation sim{setup(delta, 0_K)};
                Plan plan;
                plan.add<simulation::limit::Attempts>().set_limit(3);
                ut::expect(sim.run(plan) == simulation::Status::analysed);
                ut::expect(sim.step() == Step{3});
                ut::expect(sim.rejections() == Step{0});
                ut::expect(sim.microstate().spin(0) == -1);
                ut::expect(sim.rng().state() == simulation::RNG{seed}.state());
            }
        };

        "uphill acceptance matches the seeded Boltzmann draws"_test = [] {
            const Energy delta{0.025_eV};
            const Temperature temperature{300_K};
            Simulation sim{setup(delta, temperature)};
            simulation::RNG reference{seed};
            const double probability{physics::equations::kinetics::boltzmann_factor(delta, temperature).value()};
            Step accepted{};
            for (Step i{}; i < 100; ++i)
                if (reference.probability().value() < probability) ++accepted;
            Plan plan;
            plan.add<simulation::limit::Attempts>().set_limit(100);
            ut::expect(sim.run(plan) == simulation::Status::analysed);
            ut::expect(sim.step() == accepted);
            ut::expect(sim.rng().state() == reference.state());
            ut::expect(sim.microstate().spin(0) == (accepted % 2 == 0 ? 1 : -1));
        };

        "uphill acceptance handles an unrepresentable reciprocal thermal energy"_test = [] {
            const Temperature temperature{1.e-290};
            const Energy delta{physics::equations::kinetics::thermal_energy(temperature)};
            ut::expect(delta > Energy{});
            if (delta == Energy{}) return;
            ut::expect(not std::isfinite(1.0 / delta.value()));
            Simulation sim{setup(delta, temperature)};
            simulation::RNG reference{seed};
            const auto probability{physics::equations::kinetics::boltzmann_factor(delta, temperature)};
            Step accepted{};
            for (Step i{}; i < 100; ++i)
                if (reference.probability() < probability) ++accepted;
            Plan plan;
            plan.add<simulation::limit::Attempts>().set_limit(100);
            ut::expect(sim.run(plan) == simulation::Status::analysed);
            ut::expect(sim.step() == accepted);
            ut::expect(sim.rng().state() == reference.state());
        };

        "pause and resume preserve attempt sampling and the observer lifecycle"_test = [] {
            Simulation sim{setup(1_eV, 0_K)};
            std::stop_source stop;
            Plan plan;
            auto& probe = plan.add<Probe>().set_resolution({1, 1.0});
            probe.stop = &stop;
            plan.add<simulation::limit::Attempts>().set_limit(4);
            ut::expect(sim.run(plan, stop.get_token()) == simulation::Status::paused);
            ut::expect(sim.attempts() == Step{2});
            ut::expect(probe.starts == 1u and probe.finishes == 0u);
            ut::expect(sim.run(plan) == simulation::Status::analysed);
            ut::expect(probe.samples == std::vector<Step>{0, 1, 2, 3, 4});
            ut::expect(probe.starts == 1u and probe.finishes == 1u);
        };

        "new analysis plan starts at the current attempt count"_test = [] {
            Simulation sim{setup(1_eV, 0_K)};
            Plan first;
            first.add<simulation::limit::Attempts>().set_limit(3);
            sim.run(first);
            Plan second;
            auto& probe = second.add<Probe>().set_resolution({2, 1.0});
            second.add<simulation::limit::Attempts>().set_limit(6);
            sim.run(second);
            ut::expect(probe.samples == std::vector<Step>{3, 5, 6});
        };

        "nonfinite energies and invalid temperature are rejected"_test = [] {
            ut::expect(ut::throws<std::domain_error>([] {
                Simulation sim{setup(Energy{}, Temperature{-1.})};
            }));
            ut::expect(ut::throws<std::domain_error>([] {
                Simulation sim{setup(Energy{}, Temperature{std::numeric_limits<double>::quiet_NaN()})};
            }));
            Simulation sim{setup(Energy{std::numeric_limits<double>::infinity()}, 300_K)};
            Plan plan;
            plan.add<simulation::limit::Attempts>().set_limit(1);
            ut::expect(ut::throws<std::domain_error>([&] { sim.run(plan); }));
            ut::expect(sim.attempts() == Step{0});
        };

        "recorder and performance use attempt coordinates"_test = [] {
            auto const root{utility::file::create_unique_directory(
                std::filesystem::temp_directory_path(), "kinetalis_metropolis_test")};
            struct Cleanup
            {
                std::filesystem::path path;
                ~Cleanup() { std::error_code error; std::filesystem::remove_all(path, error); }
            } cleanup{root};
            auto config{setup(1_eV, 0_K)};
            Plan plan;
            plan.add<microstate::Recorder>(root, microstate::format::XYZ{})
                .set_resolution({1, 1.0});
            plan.add<simulation::Performance>(root).set_resolution({1, 1.0});
            plan.add<simulation::limit::Attempts>().set_limit(2);
            config.prepare_geometry(plan);
            Simulation sim{config};
            ut::expect(sim.run(plan) == simulation::Status::analysed);
            ut::expect(std::filesystem::exists(root / "microstate" / "000000 attempt_0.xyz"));
            ut::expect(std::filesystem::exists(root / "microstate" / "000001 attempt_1.xyz"));
            ut::expect(std::filesystem::exists(root / "microstate" / "000002 attempt_2.xyz"));
            ut::expect(not std::filesystem::exists(root / "microstate" / "final.xyz"));
            auto input{utility::file::wait_for_read(root / "performance.csv")};
            std::string header;
            std::getline(input, header);
            ut::expect(header == "key:attempt,runtime/s,per_attempt/ns");
            ut::expect(plan.output_resolution().find("min_snapshot_attempt") != std::string::npos);
        };
    };
}

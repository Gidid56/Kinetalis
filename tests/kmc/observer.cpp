#include "../support/simulation_fixture.h"
#include "simulation/limit.h"
#include <boost/ut.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <concepts>
#include <limits>
#include <stdexcept>
#include <stop_token>
#include <utility>
#include <vector>

namespace ut = boost::ut;
using namespace boost::ut::literals;
using namespace physics::unit::literals;

namespace
{
    using namespace kmc;
    using namespace test::simulation_fixture;

    static_assert(std::same_as<decltype(std::declval<simulation::AnalysisPlan<kmc::Simulation<TestModel>>&>().back()), simulation::Observer<TestSimulation>&>);
    static_assert(std::same_as<decltype(std::declval<simulation::AnalysisPlan<kmc::Simulation<TestModel>> const&>().back()), simulation::Observer<TestSimulation> const&>);

    ut::suite<"kmc.observer"> tests = [] {
        "invalid snapshot resolutions are rejected before execution"_test = [] {
            ut::expect(ut::throws<std::invalid_argument>([] {
                simulation::Observer<TestSimulation>::validate({ 0, 1.0 });
            }));
            for (double factor : { 0.5, std::numeric_limits<double>::infinity(),
                    std::numeric_limits<double>::quiet_NaN() })
                ut::expect(ut::throws<std::invalid_argument>([=] {
                    simulation::Observer<TestSimulation>::validate({ 1, factor });
                }));
            simulation::Observer<TestSimulation>::validate({ 1, 1.0 });
        };

        "stopping predicates use the supplied simulation without retaining a pointer"_test = [] {
            auto setup{ make_setup() };
            TestSimulation first{ setup };
            TestSimulation second{ setup };

            simulation::AnalysisPlan<kmc::Simulation<TestModel>> plan;
            plan.add<simulation::limit::Steps>().set_limit(1);
            plan.add<simulation::limit::Rejections>().set_limit(4096);

            ut::expect(not plan.stop_requested(first));
            ut::expect(not plan.stop_requested(second));

            ut::expect(first.run(plan) == simulation::Status::analysed);
            ut::expect(not plan.get<simulation::limit::Rejections>().stop_requested(first));
            ut::expect(ut::eq(first.step(), simulation::Step{ 1 }));
            ut::expect(plan.stop_requested(first));
            ut::expect(not plan.stop_requested(second));
        };

        "wall time limit uses runtime rather than physical simulation time"_test = [] {
            TestSimulation simulation{ make_setup() };
            simulation::limit::Runtime<TestSimulation> limit;
            limit.set_limit(0_s);
            ut::expect(limit.stop_requested(simulation));
            limit.set_limit(1_h);
            ut::expect(not limit.stop_requested(simulation));
            ut::expect(not limit.observes_snapshots() and limit.observes_stopping());
        };

        "rejection-only simulations terminate through the rejection limit"_test = [] {
            auto setup{ make_setup() };
            setup.model.processes().get<ClusterRule>().enabled = false;
            setup.initialize = [](lattice::SharedGeometry geometry, simulation::RNG&) {
                Elements crystal{ std::move(geometry) };
                crystal.fill(Element::Au);
                const auto neighbor{ crystal.geometry().neighbors(0).front() };
                crystal.set_element(0, Element::none);
                crystal.set_element(neighbor, Element::Ag);
                return crystal;
            };

            TestSimulation simulation{ setup };
            simulation::AnalysisPlan<kmc::Simulation<TestModel>> plan;
            auto& limit{ plan.add<simulation::limit::Rejections>().set_limit(3) };
            ut::expect(simulation.run(plan) == simulation::Status::analysed);
            ut::expect(limit.stop_requested(simulation));
            ut::expect(simulation.step() == simulation::Step{0});
            ut::expect(simulation.rejection_fraction().value() == 1.0);
            ut::expect(simulation.attempts() == simulation::Step{3});
            ut::expect(simulation.rejections() == simulation::Step{3});
            ut::expect(simulation.consecutive_rejections() == simulation::Step{3});

            simulation::AnalysisPlan<TestSimulation> next;
            next.add<simulation::limit::Rejections>().set_limit(2);
            ut::expect(simulation.run(next) == simulation::Status::analysed);
            ut::expect(simulation.attempts() == simulation::Step{5});
            ut::expect(simulation.consecutive_rejections() == simulation::Step{5});
        };

        "direct observer scheduling captures only due snapshots"_test = [] {
            struct Probe final : kmc::Observer<TestSimulation>
            {
                std::size_t count{};
                std::string_view name() const override { return "schedule-probe"; }
                void snapshot(TestSimulation const&) override { ++count; }
            };

            TestSimulation simulation{ make_setup() };
            Probe probe;
            probe.set_resolution({ 3, 1.0 });
            probe.observe_step(simulation, 0);
            probe.observe_step(simulation, 1);
            probe.observe_step(simulation, 2);
            ut::expect(ut::eq(probe.count, std::size_t{ 1 }));
            ut::expect(ut::eq(probe.next_snapshot_step(), simulation::Step{ 3 }));
            probe.observe_step(simulation, 3);
            ut::expect(ut::eq(probe.count, std::size_t{ 2 }));
            ut::expect(ut::eq(probe.next_snapshot_step(), simulation::Step{ 6 }));
        };

        "a paused session resumes exactly once and completed plans cannot restart"_test = [] {
            struct Probe final : kmc::Observer<TestSimulation>
            {
                explicit Probe(std::stop_source& stop) : stop_{ stop } { }
                std::string_view name() const override { return "lifecycle-probe"; }
                void initialize(TestSimulation const&) override { ++starts; }
                bool observes_processed() const override { return true; }
                void observe_processed(event::Record const&) override
                {
                    if (++processed == 3)
                        stop_.request_stop();
                }
                void finalize(TestSimulation const&) override { ++completions; }
                std::stop_source& stop_;
                std::size_t starts{}, processed{}, completions{};
            };

            TestSimulation simulation{ make_setup() }, other{ make_setup() };
            std::stop_source stop;
            simulation::AnalysisPlan<kmc::Simulation<TestModel>> plan;
            auto& probe{ plan.add<Probe>(stop) };
            plan.add<simulation::limit::Steps>().set_limit(8);
            plan.add<simulation::limit::Rejections>().set_limit(4096);
            using Status = simulation::AnalysisPlan<kmc::Simulation<TestModel>>::Status;
            ut::expect(plan.status() == Status::created);
            ut::expect(simulation.run(plan, stop.get_token()) == simulation::Status::paused);
            ut::expect(not plan.get<simulation::limit::Rejections>().stop_requested(simulation));
            ut::expect(plan.status() == Status::active);
            ut::expect(simulation.step() == simulation::Step{ 3 });
            ut::expect(probe.starts == 1u and probe.completions == 0u);
            ut::expect(ut::throws<std::logic_error>([&] { other.run(plan); }));
            ut::expect(other.step() == simulation::Step{});
            ut::expect(ut::throws<std::logic_error>([&] { plan.add<simulation::limit::Steps>().set_limit(9); }));
            ut::expect(ut::throws<std::logic_error>([&] { plan.set_resolution({ 1, 1.0 }); }));

            ut::expect(simulation.run(plan) == simulation::Status::analysed);
            ut::expect(not plan.get<simulation::limit::Rejections>().stop_requested(simulation));
            ut::expect(plan.status() == Status::completed);
            ut::expect(probe.starts == 1u and probe.completions == 1u);
            ut::expect(probe.processed == 8u);
            ut::expect(ut::throws<std::logic_error>([&] { simulation.run(plan); }));
            ut::expect(probe.completions == 1u);
        };

        "paused sessions cannot resume after an intervening analysis advances the simulation"_test = [] {
            TestSimulation simulation{ make_setup() };
            std::stop_source stop;
            stop.request_stop();
            simulation::AnalysisPlan<kmc::Simulation<TestModel>> paused;
            paused.add<simulation::limit::Steps>().set_limit(10);
            paused.add<simulation::limit::Rejections>().set_limit(4096);
            ut::expect(simulation.run(paused, stop.get_token()) == simulation::Status::paused);
            ut::expect(not paused.get<simulation::limit::Rejections>().stop_requested(simulation));

            simulation::AnalysisPlan<kmc::Simulation<TestModel>> intervening;
            intervening.add<simulation::limit::Steps>().set_limit(2);
            intervening.add<simulation::limit::Rejections>().set_limit(4096);
            ut::expect(simulation.run(intervening) == simulation::Status::analysed);
            ut::expect(not intervening.get<simulation::limit::Rejections>().stop_requested(simulation));
            ut::expect(ut::throws<std::logic_error>([&] { simulation.run(paused); }));
            ut::expect(simulation.step() == simulation::Step{ 2 });
        };

        "exhausted sessions finalize once"_test = [] {
            auto setup{ make_setup() };
            setup.model.processes().get<SiteRule>().enabled = false;
            setup.model.processes().get<ClusterRule>().enabled = false;
            TestSimulation simulation{ setup };
            simulation::AnalysisPlan<kmc::Simulation<TestModel>> plan;
            ut::expect(simulation.run(plan) == simulation::Status::exhausted);
            ut::expect(plan.status() == simulation::AnalysisPlan<kmc::Simulation<TestModel>>::Status::completed);
            ut::expect(ut::throws<std::logic_error>([&] { simulation.run(plan); }));
        };

        "selection subscriptions preserve outcome and registration order"_test = [] {
            struct Probe final : kmc::Observer<TestSimulation>
            {
                Probe(int id, bool accept, bool reject, std::vector<int>& calls)
                    : id_{id}, accept_{accept}, reject_{reject}, calls_{calls} {}
                std::string_view name() const override { return "selection-outcome-probe"; }
                bool observes_snapshots() const override { return false; }
                bool observes_selected() const override { return true; }
                bool observes_accepted_selection() const override { return accept_; }
                bool observes_rejected_selection() const override { return reject_; }
                void observe_selected(event::Record const& record) override
                {
                    calls_.push_back(id_ * (record.outcome == event::Outcome::accepted ? 1 : -1));
                }
                int id_;
                bool accept_, reject_;
                std::vector<int>& calls_;
            };
            TestSimulation simulation{make_setup()};
            TestSimulation::AnalysisPlan plan;
            std::vector<int> calls;
            plan.add<Probe>(1, true, false, calls);
            plan.add<Probe>(2, true, true, calls);
            plan.add<Probe>(3, false, true, calls);
            plan.add<simulation::limit::Attempts>().set_limit(100);
            ut::expect(simulation.run(plan) == simulation::Status::analysed);
            ut::expect(simulation.step() > 0u and simulation.rejections() > 0u);
            ut::expect(calls.size() == 2 * simulation.attempts());
            if (calls.size() != 2 * simulation.attempts()) return;
            std::size_t accepted{}, rejected{};
            for (std::size_t i{}; i < calls.size(); i += 2)
                if (calls[i] == 1)
                {
                    ut::expect(calls[i + 1] == 2);
                    ++accepted;
                }
                else
                {
                    ut::expect(calls[i] == -2 and calls[i + 1] == -3);
                    ++rejected;
                }
            ut::expect(accepted == simulation.step());
            ut::expect(rejected == simulation.rejections());
        };

        "observer dispatch respects subscriptions and independent snapshot deadlines"_test = [] {
            struct Probe final : kmc::Observer<TestSimulation>
            {
                explicit Probe(bool active, Resolution resolution)
                    : active_{ active } { this->set_resolution(resolution); }

                std::string_view name() const override { return "dispatch-probe"; }
            private:
                bool observes_snapshots() const override { return active_; }
                bool observes_stopping() const override { return active_; }
                bool observes_selected() const override { return active_; }
                bool observes_processed() const override { return active_; }

            public:
                // If the disabled observer is polled, it would terminate the run.
                bool stop_requested(TestSimulation const&) const override { return not active_; }
                void observe_selected(event::Record const&) override { ++selected_; }
                void observe_processed(event::Record const&) override { ++processed_; }
                void initialize(TestSimulation const&) override { ++started_; }
                void finalize(TestSimulation const&) override { ++completed_; }
                void snapshot(TestSimulation const& simulation) override
                {
                    snapshots_.push_back(simulation.step());
                }

                bool active_{};
                std::size_t selected_{}, processed_{}, started_{}, completed_{};
                std::vector<simulation::Step> snapshots_;
            };

            TestSimulation simulation{ make_setup() };
            simulation::AnalysisPlan<kmc::Simulation<TestModel>> plan;
            auto& disabled{ plan.add<Probe>(true, simulation::Observer<TestSimulation>::Resolution{ 1, 1.0 }) };
            auto& fast{ plan.add<Probe>(false, simulation::Observer<TestSimulation>::Resolution{ 2, 1.0 }) };
            auto& slow{ plan.add<Probe>(true, simulation::Observer<TestSimulation>::Resolution{ 3, 1.0 }) };
            // Settings changed after registration must be reflected at run entry.
            disabled.active_ = false;
            fast.active_ = true;
            plan.add<simulation::limit::Steps>().set_limit(5);
            plan.add<simulation::limit::Rejections>().set_limit(4096);

            ut::expect(simulation.run(plan) == simulation::Status::analysed);
            ut::expect(not plan.get<simulation::limit::Rejections>().stop_requested(simulation));
            ut::expect(ut::eq(simulation.step(), simulation::Step{ 5 }));
            ut::expect(ut::eq(disabled.started_, std::size_t{ 1 }));
            ut::expect(ut::eq(disabled.completed_, std::size_t{ 1 }));
            ut::expect(ut::eq(disabled.selected_, std::size_t{}));
            ut::expect(ut::eq(disabled.processed_, std::size_t{}));
            ut::expect(disabled.snapshots_.empty());
            ut::expect(ut::eq(fast.processed_, std::size_t{ 5 }));
            ut::expect(ut::eq(slow.processed_, std::size_t{ 5 }));
            ut::expect(ut::that % fast.selected_ >= fast.processed_);
            ut::expect(ut::eq(slow.selected_, fast.selected_));
            ut::expect(fast.snapshots_ == std::vector<simulation::Step>{ 0, 2, 4, 5 });
            ut::expect(slow.snapshots_ == std::vector<simulation::Step>{ 0, 3, 5 });
        };
    };
}

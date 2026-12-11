#include "../support/simulation_fixture.h"
#include "kmc/control.h"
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

    static_assert(std::same_as<decltype(std::declval<simulation::AnalysisPlan<kmc::RejectionTreeSimulation<TestModel>>&>().back()), simulation::Observer<TestSimulation>&>);
    static_assert(std::same_as<decltype(std::declval<simulation::AnalysisPlan<kmc::RejectionTreeSimulation<TestModel>> const&>().back()), simulation::Observer<TestSimulation> const&>);

    ut::suite<"kmc.observer"> tests = [] {
        "invalid snapshot resolutions are rejected before execution"_test = [] {
            ut::expect(ut::throws<std::invalid_argument>([] {
                simulation::ObserverBase::validate({ 0, 1.0 });
            }));
            for (double factor : { 0.5, std::numeric_limits<double>::infinity(),
                    std::numeric_limits<double>::quiet_NaN() })
                ut::expect(ut::throws<std::invalid_argument>([=] {
                    simulation::ObserverBase::validate({ 1, factor });
                }));
            simulation::ObserverBase::validate({ 1, 1.0 });
        };

        "stopping predicates use the supplied simulation without retaining a pointer"_test = [] {
            auto setup{ make_setup() };
            TestSimulation first{ setup };
            TestSimulation second{ setup };

            simulation::AnalysisPlan<kmc::RejectionTreeSimulation<TestModel>> plan;
            plan.add<control::StepLimit>(1);
            plan.add<control::RejectionLimit>(4096);

            ut::expect(not plan.stop_requested(first));
            ut::expect(not plan.stop_requested(second));

            ut::expect(first.run(plan) == simulation::Status::analysed);
            ut::expect(not plan.get<control::RejectionLimit>().stop_requested(first));
            ut::expect(ut::eq(first.step(), simulation::Step{ 1 }));
            ut::expect(plan.stop_requested(first));
            ut::expect(not plan.stop_requested(second));
        };

        "wall time limit uses runtime rather than physical simulation time"_test = [] {
            TestSimulation simulation{ make_setup() };
            control::WallTimeLimit<TestSimulation> limit{ 0_s };
            ut::expect(limit.stop_requested(simulation));
            limit.set_cap(1_h);
            ut::expect(not limit.stop_requested(simulation));
            ut::expect(not limit.observes_snapshots() and limit.observes_stopping());
        };

        "rejection limit counts consecutive selections and resets on acceptance"_test = [] {
            TestSimulation simulation{ make_setup() };
            control::RejectionLimit<TestSimulation> limit{ 2 };
            const event::Record rejected{ event::Location{ lattice::Index{0} }, 1, true, 1 };
            const event::Record accepted{ event::Location{ lattice::Index{0} }, 1, false, 1 };

            ut::expect(not limit.stop_requested(simulation));
            limit.observe_selected(rejected);
            ut::expect(not limit.stop_requested(simulation));
            limit.observe_selected(accepted);
            limit.observe_selected(rejected);
            ut::expect(not limit.stop_requested(simulation));
            limit.observe_selected(rejected);
            ut::expect(limit.stop_requested(simulation));
            ut::expect(control::RejectionLimit<TestSimulation>{0}.stop_requested(simulation));
            ut::expect(limit.subscriptions() ==
                (kmc::Subscription::selected | kmc::Subscription::stopping));
        };

        "rejection-only simulations terminate through the rejection limit"_test = [] {
            auto setup{ make_setup() };
            setup.model.processes().get<ClusterRule>().enabled = false;
            setup.initialize = [](lattice::SharedGeometry geometry, simulation::RandomEngine&) {
                Atomic crystal{ std::move(geometry) };
                crystal.fill(Element::Au);
                const auto neighbor{ crystal.geometry().neighbors(0).front() };
                crystal.set_element(0, Element::none);
                crystal.set_element(neighbor, Element::Ag);
                return crystal;
            };

            TestSimulation simulation{ setup };
            simulation::AnalysisPlan<kmc::RejectionTreeSimulation<TestModel>> plan;
            auto& limit{ plan.add<control::RejectionLimit>(3) };
            ut::expect(simulation.run(plan) == simulation::Status::analysed);
            ut::expect(limit.stop_requested(simulation));
            ut::expect(simulation.step() == simulation::Step{0});
            ut::expect(simulation.rejection_fraction().value() == 1.0);
            ut::expect(simulation.attempts() == simulation::Step{3});
            ut::expect(simulation.rejections() == simulation::Step{3});
        };

        "direct observer scheduling captures only due snapshots"_test = [] {
            struct Probe final : kmc::Observer<TestSimulation>
            {
                std::size_t count{};
                std::string_view name() const override { return "schedule-probe"; }
                void take_snapshot(TestSimulation const&) override { ++count; }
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
                void observe_started(TestSimulation const&) override { ++starts; }
                void observe_processed(event::Record const&) override
                {
                    if (++processed == 3)
                        stop_.request_stop();
                }
                void observe_completed(TestSimulation const&) override { ++completions; }
                std::stop_source& stop_;
                std::size_t starts{}, processed{}, completions{};
            };

            TestSimulation simulation{ make_setup() }, other{ make_setup() };
            std::stop_source stop;
            simulation::AnalysisPlan<kmc::RejectionTreeSimulation<TestModel>> plan;
            auto& probe{ plan.add<Probe>(stop) };
            plan.add<control::StepLimit>(8);
            plan.add<control::RejectionLimit>(4096);
            using Status = simulation::AnalysisPlan<kmc::RejectionTreeSimulation<TestModel>>::Status;
            ut::expect(plan.status() == Status::created);
            ut::expect(simulation.run(plan, stop.get_token()) == simulation::Status::paused);
            ut::expect(not plan.get<control::RejectionLimit>().stop_requested(simulation));
            ut::expect(plan.status() == Status::active);
            ut::expect(simulation.step() == simulation::Step{ 3 });
            ut::expect(probe.starts == 1u and probe.completions == 0u);
            ut::expect(ut::throws<std::logic_error>([&] { other.run(plan); }));
            ut::expect(other.step() == simulation::Step{});
            ut::expect(ut::throws<std::logic_error>([&] { plan.add<control::StepLimit>(9); }));
            ut::expect(ut::throws<std::logic_error>([&] { plan.set_resolution({ 1, 1.0 }); }));

            ut::expect(simulation.run(plan) == simulation::Status::analysed);
            ut::expect(not plan.get<control::RejectionLimit>().stop_requested(simulation));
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
            simulation::AnalysisPlan<kmc::RejectionTreeSimulation<TestModel>> paused;
            paused.add<control::StepLimit>(10);
            paused.add<control::RejectionLimit>(4096);
            ut::expect(simulation.run(paused, stop.get_token()) == simulation::Status::paused);
            ut::expect(not paused.get<control::RejectionLimit>().stop_requested(simulation));

            simulation::AnalysisPlan<kmc::RejectionTreeSimulation<TestModel>> intervening;
            intervening.add<control::StepLimit>(2);
            intervening.add<control::RejectionLimit>(4096);
            ut::expect(simulation.run(intervening) == simulation::Status::analysed);
            ut::expect(not intervening.get<control::RejectionLimit>().stop_requested(simulation));
            ut::expect(ut::throws<std::logic_error>([&] { simulation.run(paused); }));
            ut::expect(simulation.step() == simulation::Step{ 2 });
        };

        "exhausted sessions finalize once"_test = [] {
            auto setup{ make_setup() };
            setup.model.processes().get<SiteRule>().enabled = false;
            setup.model.processes().get<ClusterRule>().enabled = false;
            TestSimulation simulation{ setup };
            simulation::AnalysisPlan<kmc::RejectionTreeSimulation<TestModel>> plan;
            ut::expect(simulation.run(plan) == simulation::Status::exhausted);
            ut::expect(plan.status() == simulation::AnalysisPlan<kmc::RejectionTreeSimulation<TestModel>>::Status::completed);
            ut::expect(ut::throws<std::logic_error>([&] { simulation.run(plan); }));
        };

        "observer dispatch respects subscriptions and independent snapshot deadlines"_test = [] {
            struct Probe final : kmc::Observer<TestSimulation>
            {
                explicit Probe(bool active, Resolution resolution)
                    : kmc::Observer<TestSimulation>{ resolution }, active_{ active } { }

                std::string_view name() const override { return "dispatch-probe"; }
            private:
                Subscription subscriptions() const override
                {
                    return active_ ? Subscription::all : Subscription::none;
                }

            public:
                // If the disabled observer is polled, it would terminate the run.
                bool stop_requested(TestSimulation const&) const override { return not active_; }
                void observe_selected(event::Record const&) override { ++selected_; }
                void observe_processed(event::Record const&) override { ++processed_; }
                void observe_started(TestSimulation const&) override { ++started_; }
                void observe_completed(TestSimulation const&) override { ++completed_; }
                void take_snapshot(TestSimulation const& simulation) override
                {
                    snapshots_.push_back(simulation.step());
                }

                bool active_{};
                std::size_t selected_{}, processed_{}, started_{}, completed_{};
                std::vector<simulation::Step> snapshots_;
            };

            TestSimulation simulation{ make_setup() };
            simulation::AnalysisPlan<kmc::RejectionTreeSimulation<TestModel>> plan;
            auto& disabled{ plan.add<Probe>(true, simulation::ObserverBase::Resolution{ 1, 1.0 }) };
            auto& fast{ plan.add<Probe>(false, simulation::ObserverBase::Resolution{ 2, 1.0 }) };
            auto& slow{ plan.add<Probe>(true, simulation::ObserverBase::Resolution{ 3, 1.0 }) };
            // Settings changed after registration must be reflected at run entry.
            disabled.active_ = false;
            fast.active_ = true;
            plan.add<control::StepLimit>(5);
            plan.add<control::RejectionLimit>(4096);

            ut::expect(simulation.run(plan) == simulation::Status::analysed);
            ut::expect(not plan.get<control::RejectionLimit>().stop_requested(simulation));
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
            ut::expect(fast.snapshots_ == std::vector<simulation::Step>{ 0, 2, 4 } or
                       fast.snapshots_ == std::vector<simulation::Step>{ 1, 2, 4 });
            ut::expect(slow.snapshots_ == std::vector<simulation::Step>{ 0, 3 } or
                       slow.snapshots_ == std::vector<simulation::Step>{ 1, 3 });
        };
    };
}

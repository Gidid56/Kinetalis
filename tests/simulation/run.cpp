#include "simulation/analysis_plan.h"
#include "simulation/limit.h"

#include <boost/ut.hpp>
#include <stop_token>
#include <stdexcept>
#include <vector>


namespace ut = boost::ut;
using namespace boost::ut::literals;

namespace
{
    // Alternating rejected and accepted moves, without physical time or KMC.
    class TestSimulation final : public simulation::Base
    {
    public:
        TestSimulation() : Base{ simulation::Seed{1,2,3,4,5,6,7,8} } {}
        void attempt(bool accepted) { record_attempt(accepted); }

    private:
        friend class simulation::Base;
        bool iterate(simulation::AnalysisPlan<TestSimulation>&)
        {
            if (attempts() == 10)
                return false;
            record_attempt(attempts() % 2 == 1);
            return true;
        }
    };

    using Plan = simulation::AnalysisPlan<TestSimulation>;

    class RejectingSimulation final : public simulation::Base
    {
    public:
        RejectingSimulation() : Base{ simulation::Seed{1,2,3,4,5,6,7,8} } {}
        std::stop_source* pause_after_attempt{};

    private:
        friend class simulation::Base;
        bool iterate(simulation::AnalysisPlan<RejectingSimulation>&)
        {
            record_attempt(false);
            if (pause_after_attempt)
                pause_after_attempt->request_stop();
            return true;
        }
    };

    // Deterministic clock for testing runtime polling without real delays.
    class ClockSimulation final : public simulation::Base
    {
    public:
        ClockSimulation() : Base{simulation::Seed{1,2,3,4,5,6,7,8}} {}
        mutable std::vector<simulation::Step> queries;
        std::stop_source* pause{};
        simulation::Step sampling_step() const noexcept { return attempts(); }
        physics::quantity::Duration run_duration() const
        {
            queries.push_back(attempts());
            return physics::quantity::Duration{static_cast<double>(attempts())};
        }
    private:
        friend class simulation::Base;
        bool iterate(simulation::AnalysisPlan<ClockSimulation>&)
        {
            record_attempt(false);
            if (pause and attempts() == 2) pause->request_stop();
            return true;
        }
    };

    struct Probe : simulation::Observer<TestSimulation>
    {
        explicit Probe(std::stop_source* stop = nullptr) : stop_{ stop } {}
        std::string_view name() const override { return "probe"; }
        void initialize(TestSimulation const&) override { ++starts; }
        void finalize(TestSimulation const&) override { ++completions; }
        void snapshot(TestSimulation const& sim) override
        {
            ++snapshots;
            if (stop_ and sim.step() == 1)
                stop_->request_stop();
        }
        bool observes_stopping() const override { return false; }
        std::stop_source* stop_;
        unsigned starts{}, completions{}, snapshots{};
    };

    struct TypedProbe : simulation::Observer<TestSimulation>
    {
        std::string_view name() const override { return "typed_probe"; }
        void initialize(TestSimulation const& sim) override { start = &sim; }
        void finalize(TestSimulation const& sim) override { end = &sim; }
        void snapshot(TestSimulation const& sim) override { last_step = sim.step(); }
        TestSimulation const* start{}, *end{};
        simulation::Step last_step{};
    };

    static_assert(simulation::IsObserverFor<TypedProbe, TestSimulation>);
    static_assert(not simulation::IsObserverFor<TypedProbe, simulation::Base>);

    ut::suite<"simulation.run"> tests = [] {
        "typed and reusable observers coexist with the same simulation type"_test = [] {
            TestSimulation sim;
            Plan plan;
            auto& typed = plan.add<TypedProbe>().set_resolution({1, 1.0});
            auto& limit = plan.add<simulation::limit::Steps>().set_limit(2);
            static_assert(std::same_as<decltype(limit), simulation::limit::Steps<TestSimulation>&>);
            ut::expect(&plan.get<simulation::limit::Steps>() == &limit);
            ut::expect(sim.run(plan) == simulation::Status::analysed);
            ut::expect(typed.start == &sim and typed.end == &sim);
            ut::expect(typed.last_step == simulation::Step{2});
        };

        "runtime polling is attempt based and immediate after resume"_test = [] {
            using Duration = physics::quantity::Duration;
            ClockSimulation sim;
            simulation::AnalysisPlan<ClockSimulation> plan;
            auto& limit{plan.add<simulation::limit::Runtime>().set_limit(Duration{4.0}).set_poll_interval(3)};
            ut::expect(ut::throws<std::invalid_argument>([&] { limit.set_poll_interval(0); }));
            std::stop_source stop;
            sim.pause = &stop;
            ut::expect(sim.run(plan, stop.get_token()) == simulation::Status::paused);
            ut::expect(sim.attempts() == 2u);
            ut::expect(sim.queries == std::vector<simulation::Step>{0});
            sim.pause = nullptr;
            ut::expect(sim.run(plan) == simulation::Status::analysed);
            ut::expect(sim.attempts() == 5u);
            ut::expect(sim.queries == std::vector<simulation::Step>{0, 2, 5});
            ut::expect(plan.stop_requested(sim));
            ut::expect(sim.queries.back() == 5u);

            ClockSimulation exact;
            simulation::AnalysisPlan<ClockSimulation> exact_plan;
            exact_plan.add<simulation::limit::Runtime>().set_limit(Duration{4.0});
            ut::expect(exact.run(exact_plan) == simulation::Status::analysed);
            ut::expect(exact.attempts() == 4u);
            ut::expect(exact.queries == std::vector<simulation::Step>{0,1,2,3,4});
        };

        "timed sampling captures its interval across pause and resume"_test = [] {
            ClockSimulation sim;
            simulation::AnalysisPlan<ClockSimulation> plan;
            auto& timing{ plan.add<simulation::limit::TimedSampling>().set_limit(5).set_start(2) };
            ut::expect(not plan.stop_requested(sim));
            ut::expect(sim.queries.empty());
            ut::expect(ut::throws<std::logic_error>([&] { timing.time_per_step(); }));

            std::stop_source stop;
            sim.pause = &stop;
            ut::expect(sim.run(plan, stop.get_token()) == simulation::Status::paused);
            ut::expect(sim.attempts() == 2u);
            ut::expect(sim.queries == std::vector<simulation::Step>{2});
            ut::expect(ut::throws<std::logic_error>([&] { timing.time_per_step(); }));

            sim.pause = nullptr;
            ut::expect(sim.run(plan) == simulation::Status::analysed);
            ut::expect(sim.attempts() == 5u);
            ut::expect(sim.queries == std::vector<simulation::Step>{2, 5});
            ut::expect(timing.time_per_step().value() == 1.);
        };

        "timed sampling validates interval and rejects incomplete results"_test = [] {
            TestSimulation invalid;
            Plan invalid_plan;
            invalid_plan.add<simulation::limit::TimedSampling>().set_limit(2).set_start(2);
            ut::expect(ut::throws<std::invalid_argument>([&] { invalid.run(invalid_plan); }));
            TestSimulation sim;
            Plan plan;
            auto& timing{ plan.add<simulation::limit::TimedSampling>().set_limit(4).set_start(1) };
            plan.add<simulation::limit::Steps>().set_limit(2);
            ut::expect(sim.run(plan) == simulation::Status::analysed);
            ut::expect(sim.step() == 2u);
            ut::expect(ut::throws<std::logic_error>([&] { timing.time_per_step(); }));
        };

        "generic run tracks accepted and rejected moves independently"_test = [] {
            TestSimulation sim;
            Plan plan;
            plan.add<simulation::limit::Attempts>().set_limit(5);
            ut::expect(sim.run(plan) == simulation::Status::analysed);
            ut::expect(sim.step() == simulation::Step{2});
            ut::expect(sim.attempts() == simulation::Step{5});
            ut::expect(sim.rejections() == simulation::Step{3});
            ut::expect(sim.rejection_fraction().value() == 0.6);
        };

        "rejection limit is independent of KMC events and resets on acceptance"_test = [] {
            TestSimulation sim;
            simulation::limit::Rejections<TestSimulation> limit;
            limit.set_limit(2);
            limit.initialize(sim);
            ut::expect(not limit.observes_snapshots() and limit.observes_stopping());
            sim.attempt(false);
            ut::expect(sim.consecutive_rejections() == simulation::Step{1});
            ut::expect(not limit.stop_requested(sim));
            sim.attempt(true);
            ut::expect(sim.consecutive_rejections() == simulation::Step{0});
            sim.attempt(false);
            ut::expect(not limit.stop_requested(sim));
            sim.attempt(false);
            ut::expect(limit.stop_requested(sim));
            ut::expect(simulation::limit::Rejections<TestSimulation>{}.set_limit(0).stop_requested(sim));
            limit.initialize(sim);
            ut::expect(not limit.stop_requested(sim));
            sim.attempt(false);
            ut::expect(not limit.stop_requested(sim));
            sim.attempt(false);
            ut::expect(limit.stop_requested(sim));
        };

        "new plans exclude previous rejections while paused plans preserve their streak"_test = [] {
            RejectingSimulation sim;
            simulation::AnalysisPlan<RejectingSimulation> first;
            first.add<simulation::limit::Rejections>().set_limit(3);
            ut::expect(sim.run(first) == simulation::Status::analysed);
            ut::expect(sim.attempts() == simulation::Step{3});

            simulation::AnalysisPlan<RejectingSimulation> next;
            auto& limit = next.add<simulation::limit::Rejections>().set_limit(2);
            std::stop_source stop;
            sim.pause_after_attempt = &stop;
            ut::expect(sim.run(next, stop.get_token()) == simulation::Status::paused);
            ut::expect(sim.attempts() == simulation::Step{4});
            ut::expect(not limit.stop_requested(sim));

            sim.pause_after_attempt = nullptr;
            ut::expect(sim.run(next) == simulation::Status::analysed);
            ut::expect(sim.attempts() == simulation::Step{5});
            ut::expect(sim.consecutive_rejections() == simulation::Step{5});
            ut::expect(limit.stop_requested(sim));
        };

        "generic session pauses and resumes with accepted-step snapshots"_test = [] {
            TestSimulation sim;
            std::stop_source stop;
            Plan plan;
            auto& probe = plan.add<Probe>(&stop).set_resolution({1, 1.0});
            plan.add<simulation::limit::Steps>().set_limit(3);
            ut::expect(sim.run(plan, stop.get_token()) == simulation::Status::paused);
            ut::expect(sim.step() == simulation::Step{1});
            ut::expect(sim.attempts() == simulation::Step{2});
            ut::expect(probe.starts == 1u and probe.completions == 0u);
            ut::expect(sim.run(plan) == simulation::Status::analysed);
            ut::expect(sim.step() == simulation::Step{3});
            ut::expect(probe.starts == 1u and probe.completions == 1u);
            ut::expect(probe.snapshots == 4u);
        };

        "mixed snapshot deadlines preserve ordering across pause and resume"_test = [] {
            struct Scheduled : simulation::Observer<TestSimulation>
            {
                explicit Scheduled(std::string_view id) : id_{id} {}
                std::string_view name() const override { return id_; }
                std::string_view id_;
            };
            TestSimulation sim;
            Plan plan;
            plan.add<Scheduled>("first").set_resolution({2, 1.0});
            plan.add<Scheduled>("second").set_resolution({3, 1.0});
            plan.add<Scheduled>("third").set_resolution({1, 2.0});
            plan.add<simulation::limit::Steps>().set_limit(5);
            std::stop_source stop;
            std::vector<std::pair<std::string_view, simulation::Step>> observed;
            plan.set_snapshot_consumer([&](auto const& observer, auto const& simulation) {
                observed.emplace_back(observer.name(), simulation.step());
                if (simulation.step() == 3) stop.request_stop();
            });
            ut::expect(sim.run(plan, stop.get_token()) == simulation::Status::paused);
            ut::expect(sim.run(plan) == simulation::Status::analysed);
            const decltype(observed) expected{
                {"first", 0}, {"second", 0}, {"third", 0},
                {"third", 1}, {"first", 2}, {"third", 2},
                {"second", 3}, {"first", 4}, {"third", 4},
                {"first", 5}, {"second", 5}, {"third", 5}};
            ut::expect(observed == expected);
        };

        "intervening rejected attempts invalidate a paused session"_test = [] {
            TestSimulation sim;
            std::stop_source stop;
            stop.request_stop();
            Plan paused;
            ut::expect(sim.run(paused, stop.get_token()) == simulation::Status::paused);
            Plan intervening;
            intervening.add<simulation::limit::Attempts>().set_limit(1);
            ut::expect(sim.run(intervening) == simulation::Status::analysed);
            ut::expect(sim.step() == simulation::Step{});
            ut::expect(ut::throws<std::logic_error>([&] { sim.run(paused); }));
        };

        "zero-step session takes one snapshot before finalization"_test = [] {
            TestSimulation sim;
            Plan plan;
            auto& probe = plan.add<Probe>();
            plan.add<simulation::limit::Steps>().set_limit(0);
            ut::expect(sim.run(plan) == simulation::Status::analysed);
            ut::expect(probe.starts == 1u and probe.snapshots == 1u and probe.completions == 1u);
        };

        "exhaustion finalizes without recording a further attempt"_test = [] {
            TestSimulation sim;
            Plan plan;
            auto& probe = plan.add<Probe>();
            ut::expect(sim.run(plan) == simulation::Status::exhausted);
            ut::expect(sim.attempts() == simulation::Step{10});
            ut::expect(sim.step() == simulation::Step{5});
            ut::expect(probe.completions == 1u);
            ut::expect(probe.snapshots == 2u);
        };
    };
}

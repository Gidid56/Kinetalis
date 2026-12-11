#include "simulation/analysis_plan.h"
#include "simulation/control.h"

#include <boost/ut.hpp>
#include <stop_token>
#include <stdexcept>

namespace ut = boost::ut;
using namespace boost::ut::literals;

namespace
{
    // Alternating rejected and accepted moves, without physical time or KMC.
    class TestSimulation final : public simulation::Base
    {
    public:
        TestSimulation() : Base{ simulation::Seed{1,2,3,4,5,6,7,8} } {}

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
            auto& limit = plan.add<control::StepLimit>(2);
            static_assert(std::same_as<decltype(limit), control::StepLimit<TestSimulation>&>);
            ut::expect(&plan.get<control::StepLimit>() == &limit);
            ut::expect(sim.run(plan) == simulation::Status::analysed);
            ut::expect(typed.start == &sim and typed.end == &sim);
            ut::expect(typed.last_step == simulation::Step{2});
        };

        "generic run tracks accepted and rejected moves independently"_test = [] {
            TestSimulation sim;
            Plan plan;
            plan.add<control::AttemptLimit>(5);
            ut::expect(sim.run(plan) == simulation::Status::analysed);
            ut::expect(sim.step() == simulation::Step{2});
            ut::expect(sim.attempts() == simulation::Step{5});
            ut::expect(sim.rejections() == simulation::Step{3});
            ut::expect(sim.rejection_fraction().value() == 0.6);
        };

        "generic session pauses and resumes with accepted-step snapshots"_test = [] {
            TestSimulation sim;
            std::stop_source stop;
            Plan plan;
            auto& probe = plan.add<Probe>(&stop).set_resolution({1, 1.0});
            plan.add<control::StepLimit>(3);
            ut::expect(sim.run(plan, stop.get_token()) == simulation::Status::paused);
            ut::expect(sim.step() == simulation::Step{1});
            ut::expect(sim.attempts() == simulation::Step{2});
            ut::expect(probe.starts == 1u and probe.completions == 0u);
            ut::expect(sim.run(plan) == simulation::Status::analysed);
            ut::expect(sim.step() == simulation::Step{3});
            ut::expect(probe.starts == 1u and probe.completions == 1u);
            ut::expect(probe.snapshots == 4u);
        };

        "intervening rejected attempts invalidate a paused session"_test = [] {
            TestSimulation sim;
            std::stop_source stop;
            stop.request_stop();
            Plan paused;
            ut::expect(sim.run(paused, stop.get_token()) == simulation::Status::paused);
            Plan intervening;
            intervening.add<control::AttemptLimit>(1);
            ut::expect(sim.run(intervening) == simulation::Status::analysed);
            ut::expect(sim.step() == simulation::Step{});
            ut::expect(ut::throws<std::logic_error>([&] { sim.run(paused); }));
        };

        "zero-step session takes one snapshot before finalization"_test = [] {
            TestSimulation sim;
            Plan plan;
            auto& probe = plan.add<Probe>();
            plan.add<control::StepLimit>(0);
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

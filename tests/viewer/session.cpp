#include "viewer/session.h"
#include "viewer/controller.h"
#include "viewer/scientific/history.h"
#include "viewer/number_format.h"
#include "viewer/synchronization/state_buffer.h"
#include "simulation/limit.h"
#include <boost/ut.hpp>
#include <array>
#include <stop_token>
#include <vector>

namespace ut = boost::ut;
using namespace boost::ut::literals;

namespace
{
    // This algorithm has neither atoms nor KMC nor physical time.
    class TestSimulation final : public simulation::Base
    {
    public:
        struct Setup {};
        explicit TestSimulation(Setup const&) : Base{simulation::Seed{1,2,3,4,5,6,7,8}} {}
    private:
        friend class simulation::Base;
        bool iterate(simulation::AnalysisPlan<TestSimulation>&)
        {
            record_attempt(attempts() % 2 != 0);
            return true;
        }
    };

    class AttemptSimulation final : public simulation::Base
    {
    public:
        struct Setup {};
        explicit AttemptSimulation(Setup const&) : Base{simulation::Seed{1,2,3,4,5,6,7,8}} {}
        static constexpr std::string_view sampling_coordinate_name{"attempt"};
        simulation::Step sampling_step() const noexcept { return attempts(); }
    private:
        friend class simulation::Base;
        bool iterate(simulation::AnalysisPlan<AttemptSimulation>&)
        {
            record_attempt(false);
            return true;
        }
    };

    struct Measurement : simulation::Observer<TestSimulation>
    {
        explicit Measurement(std::string label) : label_{std::move(label)} {}
        std::string_view name() const override { return label_; }
        void snapshot(TestSimulation const& sim) override { value = static_cast<double>(sim.attempts()); }
        void describe(simulation::Observables& out) const override
        {
            out.series("Attempts", "", value);
        }
        bool observes_stopping() const override { return false; }
        std::string label_;
        double value{};
    };

    ut::suite<"viewer.session"> tests = [] {
        "sample buffer rejects zero capacity"_test = [] {
            ut::expect(ut::throws<std::invalid_argument>([] { viewer::SampleBuffer buffer{0}; }));
        };

        "state transfer coalesces updates and handles partial words"_test = [] {
            viewer::StateBuffer<std::uint32_t> buffer{65};
            buffer.publish(0, 1);
            buffer.publish(0, 9);
            buffer.publish(64, 7);
            std::vector<std::pair<std::size_t, std::uint32_t>> seen;
            ut::expect(buffer.consume([&](auto i, auto state) { seen.emplace_back(i, state); }));
            ut::expect(seen.size() == std::size_t{2});
            ut::expect(seen.front().first == std::size_t{0} and seen.front().second == std::uint32_t{9});
            ut::expect(seen.back().first == std::size_t{64} and seen.back().second == std::uint32_t{7});
            ut::expect(not buffer.consume([](auto, auto) {}));
            buffer.mark(64);
            ut::expect(buffer.consume([](auto, auto value) { ut::expect(value == std::uint32_t{7}); }));
        };

        "conditional publication preserves zero initialization and explicit dirty marks"_test = [] {
            viewer::StateBuffer<std::uint16_t> buffer{65};
            buffer.publish(0, 0);
            buffer.publish(64, 0);
            std::size_t updates{};
            ut::expect(buffer.consume([&](auto, auto value) {
                ut::expect(value == std::uint16_t{0});
                ++updates;
            }));
            ut::expect(updates == 2u);
            buffer.publish_if_changed(0, 0);
            buffer.publish_if_changed(64, 0);
            ut::expect(not buffer.consume([](auto, auto) {}));
            buffer.publish_if_changed(64, 42);
            buffer.publish_if_changed(64, 42);
            ut::expect(buffer.consume([](auto index, auto value) {
                ut::expect(index == 64u and value == std::uint16_t{42});
            }));
            buffer.publish_if_changed(64, 42);
            ut::expect(not buffer.consume([](auto, auto) {}));
            buffer.mark(64);
            ut::expect(buffer.consume([](auto index, auto value) {
                ut::expect(index == 64u and value == std::uint16_t{42});
            }));
        };

        "non KMC session publishes actual independent snapshot coordinates"_test = [] {
            viewer::Session<TestSimulation> session{{}, [](auto const&) {
                simulation::AnalysisPlan<TestSimulation> plan;
                plan.add<Measurement>("fast").set_resolution({2, 1.0});
                plan.add<Measurement>("slow").set_resolution({3, 1.0});
                plan.add<simulation::limit::Steps>().set_limit(5);
                return plan;
            }};
            ut::expect(session.algorithm_name().empty());
            session.run({});
            ut::expect(session.completed());
            auto batch = session.samples().consume();
            ut::expect(batch.progress.has_value());
            ut::expect(batch.progress->coordinates.step == simulation::Step{5});
            ut::expect(batch.progress->coordinates.attempts == simulation::Step{10});
            ut::expect(batch.progress->rejection_fraction == 0.5);
            ut::expect(not batch.progress->coordinates.time_seconds.has_value());
            viewer::ScientificHistory history;
            history.consume(std::move(batch));
            auto const& fast = history.panels.at({0, "Attempts"}).curves.at("Attempts");
            auto const& slow = history.panels.at({1, "Attempts"}).curves.at("Attempts");
            ut::expect(fast.y == std::vector<double>{0, 4, 8, 10});
            ut::expect(slow.y == std::vector<double>{0, 6, 10});
            ut::expect(fast.coordinates.back().attempts == simulation::Step{10});
            ut::expect(slow.coordinates[1].step == simulation::Step{3});
        };

        "attempt-based performance is available even when all proposals are rejected"_test = [] {
            viewer::Session<AttemptSimulation> session{{}, [](auto const&) {
                simulation::AnalysisPlan<AttemptSimulation> plan;
                plan.add<simulation::limit::Attempts>().set_limit(10);
                return plan;
            }};
            session.run({});
            auto batch = session.samples().consume();
            ut::expect(batch.progress.has_value());
            if (not batch.progress) return;
            auto const& progress = *batch.progress;
            ut::expect(progress.coordinates.step == simulation::Step{0});
            ut::expect(progress.coordinates.attempts == simulation::Step{10});
            ut::expect(progress.rejection_fraction == 1.0);
            bool found{};
            for (auto const& [key, value] : progress.properties)
                if (key == "Performance")
                {
                    found = true;
                    ut::expect(value == std::format("{:.4g} ns/attempt",
                        1.e9 * progress.coordinates.runtime_seconds / 10));
                }
            ut::expect(found);
        };

        "viewer bindings configure the session once before execution"_test = [] {
            bool bound{};
            viewer::Session<TestSimulation> session{{}, [](auto const&) {
                simulation::AnalysisPlan<TestSimulation> plan;
                plan.add<simulation::limit::Steps>().set_limit(2);
                return plan;
            }, [&](TestSimulation const& sim, auto& plan) {
                plan.template add<Measurement>("bound").set_resolution({1, 1.0});
                bound = sim.step() == 0;
            }};
            ut::expect(bound);
            session.run({});
            viewer::ScientificHistory history;
            history.consume(session.samples().consume());
            auto const& curve = history.panels.at({1, "Attempts"}).curves.at("Attempts");
            ut::expect(curve.y == std::vector<double>{0, 2, 4});
        };

        "history defaults to accepted steps and honors available observer coordinates"_test = [] {
            using C = simulation::observable::Coordinate;
            viewer::SampleBuffer buffer{4};
            simulation::Observables data;
            data.series("Default", "", 1.0);
            data.series("Time", "", 2.0, C::physical_time);
            data.series("Sweeps", "", 3.0, C::sweeps);
            buffer.publish(viewer::ScientificSample{0, "observer", {2, 4, 1.0, 3.0, {}}, std::move(data)});
            viewer::ScientificHistory history;
            history.consume(buffer.consume());
            ut::expect(history.panels.at({0, "Default"}).axis == C::steps);
            ut::expect(history.panels.at({0, "Time"}).axis == C::physical_time);
            ut::expect(history.panels.at({0, "Sweeps"}).axis == C::steps);
            history.panels.at({0, "Default"}).axis = C::attempts;
            simulation::Observables next;
            next.series("Default", "", 2.0);
            buffer.publish(viewer::ScientificSample{0, "observer", {3, 6, 2.0, 4.0, {}}, std::move(next)});
            history.consume(buffer.consume());
            ut::expect(history.panels.at({0, "Default"}).axis == C::attempts);
        };

        "numeric property formatting groups integer digits without changing precision"_test = [] {
            using viewer::ui::group_number;
            ut::expect(group_number("22371448") == "22,371,448");
            ut::expect(group_number("3695 ns/step") == "3,695 ns/step");
            ut::expect(group_number("-12345.67 nm") == "-12,345.67 nm");
            ut::expect(group_number("7.6078e+07 s") == "7.6078e+07 s");
            ut::expect(group_number("2026-12-12") == "2026-12-12");
            ut::expect(group_number("Ag") == "Ag");
            ut::expect(group_number("123") == "123");
            ut::expect(group_number("123456") == "123,456");
            ut::expect(group_number("+123456789") == "+123,456,789");
        };

        "bounded scientific channel and display history report discarded data"_test = [] {
            viewer::SampleBuffer buffer{2};
            auto publish = [&](simulation::Step step) {
                simulation::Observables data;
                data.series("Energy", "eV", static_cast<double>(step));
                buffer.publish(viewer::ScientificSample{0, "energy", {step,step,0,{},{}}, std::move(data)});
            };
            publish(1); publish(2); publish(3);
            auto batch = buffer.consume();
            ut::expect(batch.dropped == std::size_t{1});
            ut::expect(batch.samples.size() == std::size_t{2});
            viewer::ScientificHistory history{4};
            history.consume(std::move(batch));
            for (simulation::Step step{4}; step < 20; ++step)
            {
                publish(step);
                history.consume(buffer.consume());
            }
            auto const& panel = history.panels.at({0, "Energy"});
            auto const& curve = panel.curves.at("Energy");
            ut::expect(curve.y.size() <= std::size_t{4});
            ut::expect(curve.y.front() == 2.0 and curve.y.back() == 19.0);
            ut::expect(panel.decimated > std::size_t{0});
            ut::expect(history.dropped == std::size_t{1});
        };
    };
}

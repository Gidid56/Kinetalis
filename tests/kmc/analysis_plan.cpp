#include "simulation/analysis_plan.h"
#include "simulation/limit.h"
#include "kmc/simulation.h"
#include "microstate/recorder.h"

#include <boost/ut.hpp>
#include <concepts>
#include <utility>

namespace ut = boost::ut;
using namespace boost::ut::literals;

namespace
{
    struct FirstModel {};
    struct SecondModel {};

    template <class M_>
    struct TestSimulation : simulation::Base
    {
        using Model = M_;
        using EventObserver = kmc::EventObserver;
    };

    using First = TestSimulation<FirstModel>;
    using Second = TestSimulation<SecondModel>;
    struct GenericSimulation : simulation::Base {};

    struct ScalarState { int value{42}; };
    struct ScalarSimulation
    {
        using Microstate = ScalarState;
        ScalarState const& microstate() const { return state; }
        simulation::Step step() const { return 0; }
        simulation::Step attempts() const { return 0; }
        ScalarState state;
    };
    struct TextFormat
    {
        static constexpr auto file_type{utility::file::Type::txt};
        std::string serialize(ScalarState const& state) const { return std::to_string(state.value); }
    };
    using TextRecorder = microstate::Recorder<ScalarSimulation>;
    using ScalarPlan = simulation::AnalysisPlan<ScalarSimulation>;
    using FirstPlan = simulation::AnalysisPlan<First>;
    using SecondPlan = simulation::AnalysisPlan<Second>;

    template <class Simulation_>
    struct GenericObserver : simulation::Observer<Simulation_>
    {
        std::string_view name() const override { return "generic"; }
    };

    struct PositionObserver : GenericObserver<First>
    {
        static constexpr auto geometry_storage{lattice::geometry::Storage::positions};
    };

    struct BasisObserver : GenericObserver<First>
    {
        static constexpr auto geometry_storage{lattice::geometry::Storage::basis_indices};
    };

    struct LocalObserver : kmc::Observer<First>
    {
        std::string_view name() const override { return "local"; }
    };

    struct UnsupportedEventObserver : simulation::Observer<GenericSimulation>, kmc::EventObserver
    {
        std::string_view name() const override { return "unsupported_event"; }
    };

    static_assert(not simulation::IsObserverFor<UnsupportedEventObserver, GenericSimulation>);

    template <class Plan_, class Observer_>
    concept IsAddable = requires(Plan_& plan) { plan.template add<Observer_>(); };

    template <class Plan_, template <class> class Observer_>
    concept IsObserverTemplateAddable = requires(Plan_& plan) { plan.template add<Observer_>(); };

    template <class Recorder_, class Format_>
    concept IsFormatSettable = requires(Recorder_& recorder, Format_ format) {
        recorder.set_format(format);
    };

    static_assert(IsObserverTemplateAddable<ScalarPlan, microstate::Recorder>);
    static_assert(not IsObserverTemplateAddable<FirstPlan, microstate::Recorder>);
    static_assert(IsFormatSettable<TextRecorder, TextFormat>);
    static_assert(not IsFormatSettable<TextRecorder, microstate::format::XYZ>);
    static_assert(IsObserverTemplateAddable<FirstPlan, GenericObserver>);
    static_assert(IsObserverTemplateAddable<SecondPlan, GenericObserver>);
    static_assert(IsAddable<FirstPlan, GenericObserver<First>>);
    static_assert(not IsAddable<SecondPlan, GenericObserver<First>>);
    static_assert(IsAddable<FirstPlan, LocalObserver>);
    static_assert(not IsAddable<SecondPlan, LocalObserver>);
    static_assert(not IsAddable<FirstPlan, GenericObserver<simulation::Base>>);
    static_assert(not IsAddable<FirstPlan, int>);
    static_assert(std::same_as<FirstPlan::Simulation, First>);
    static_assert(std::same_as<FirstPlan::Observer, simulation::Observer<First>>);

    ut::suite<"kmc.analysis_plan"> tests = [] {
        "observer geometry data is opt-in"_test = [] {
            using lattice::geometry::Storage;
            FirstPlan plan;
            ut::expect(plan.geometry_storage() == Storage::none);
            plan.add<PositionObserver>();
            ut::expect(plan.geometry_storage() == Storage::positions);
            plan.add<BasisObserver>();
            ut::expect(plan.geometry_storage() == Storage::all);

            FirstPlan unknown;
            unknown.add<GenericObserver>();
            ut::expect(unknown.geometry_storage() == Storage::none);
            unknown.add<PositionObserver>();
            ut::expect(unknown.geometry_storage() == Storage::positions);
        };


        "generic recorder accepts a non-atomic format"_test = [] {
            ScalarPlan plan;
            auto const root{utility::file::create_unique_directory(
                std::filesystem::temp_directory_path(), "kinetalis_recorder_test")};
            struct Cleanup
            {
                std::filesystem::path path;
                ~Cleanup() { std::error_code error; std::filesystem::remove_all(path, error); }
            } cleanup{root};

            auto& recorder{plan.add<microstate::Recorder>(root).set_format(TextFormat{})};
            static_assert(std::same_as<decltype(recorder), TextRecorder&>);
            ut::expect(plan.find<microstate::Recorder>() == &recorder);
            ut::expect(&plan.get<microstate::Recorder>() == &recorder);
            ut::expect(plan.settings().find("format = txt") != std::string::npos);
            ScalarSimulation sim;
            plan.refresh_subscriptions();
            plan.observe_started(sim);
            plan.observe_completed(sim);
            auto input{utility::file::wait_for_read(root / "microstate" / "000000 step_0.txt")};
            int value{};
            input >> value;
            ut::expect(value == 42);
            ut::expect(not std::filesystem::exists(root / "microstate" / "final.txt"));
        };

        "recorder rejects missing format configuration"_test = [] {
            ScalarPlan plan;
            plan.add<microstate::Recorder>();
            ScalarSimulation sim;
            plan.refresh_subscriptions();
            ut::expect(ut::throws<std::logic_error>([&] { plan.observe_started(sim); }));
        };

        "observer templates and concrete observers share typed storage"_test = [] {
            FirstPlan plan;
            auto& generic{ plan.add<GenericObserver>() };
            auto& local{ plan.add<LocalObserver>() };
            auto& limit{ plan.add<simulation::limit::Steps>().set_limit(10) };
            static_assert(std::same_as<decltype(generic), GenericObserver<First>&>);
            static_assert(std::same_as<decltype(limit), simulation::limit::Steps<First>&>);

            ut::expect(plan.size() == 3u);
            ut::expect(plan.find<GenericObserver>() == &generic);
            ut::expect(plan.find<GenericObserver<First>>() == &generic);
            ut::expect(&plan.get<LocalObserver>() == &local);
            ut::expect(&plan.get<simulation::limit::Steps>() == &limit);
            ut::expect(&plan.get<simulation::limit::Steps<First>>() == &limit);
            ut::expect(plan.status() == FirstPlan::Status::created);
        };

        "the same observer template adapts to a different simulation"_test = [] {
            SecondPlan plan;
            auto& observer{ plan.add<GenericObserver>() };
            static_assert(std::same_as<decltype(observer), GenericObserver<Second>&>);
            ut::expect(plan.find<GenericObserver>() == &observer);
            ut::expect(plan.size() == 1u);
        };
    };
}

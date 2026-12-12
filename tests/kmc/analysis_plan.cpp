#include "simulation/analysis_plan.h"
#include "simulation/limit.h"
#include "kmc/simulation.h"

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
    using FirstPlan = simulation::AnalysisPlan<First>;
    using SecondPlan = simulation::AnalysisPlan<Second>;

    template <class Simulation_>
    struct GenericObserver : simulation::Observer<Simulation_>
    {
        std::string_view name() const override { return "generic"; }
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

#include "simulation/analysis_plan.h"
#include "simulation/control.h"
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

    template <class M>
    struct TestSimulation : kmc::Simulation
    {
        using ModelType = M;
    };

    using First = TestSimulation<FirstModel>;
    using Second = TestSimulation<SecondModel>;
    using FirstPlan = simulation::AnalysisPlan<First>;
    using SecondPlan = simulation::AnalysisPlan<Second>;

    template <class SimulationT>
    struct GenericObserver : simulation::Observer<SimulationT>
    {
        std::string_view name() const override { return "generic"; }
    };

    struct LocalObserver : kmc::Observer<First>
    {
        std::string_view name() const override { return "local"; }
    };

    template <class Plan, class Observer>
    concept CanAdd = requires(Plan& plan) { plan.template add<Observer>(); };

    template <class Plan, template <class> class Observer>
    concept CanAddTemplate = requires(Plan& plan) { plan.template add<Observer>(); };

    static_assert(CanAddTemplate<FirstPlan, GenericObserver>);
    static_assert(CanAddTemplate<SecondPlan, GenericObserver>);
    static_assert(CanAdd<FirstPlan, GenericObserver<First>>);
    static_assert(not CanAdd<SecondPlan, GenericObserver<First>>);
    static_assert(CanAdd<FirstPlan, LocalObserver>);
    static_assert(not CanAdd<SecondPlan, LocalObserver>);
    static_assert(not CanAdd<FirstPlan, GenericObserver<simulation::Base>>);
    static_assert(not CanAdd<FirstPlan, int>);
    static_assert(std::same_as<FirstPlan::SimulationType, First>);
    static_assert(std::same_as<FirstPlan::ObserverType, simulation::Observer<First>>);

    ut::suite<"kmc.analysis_plan"> tests = [] {
        "observer templates and concrete observers share typed storage"_test = [] {
            FirstPlan plan;
            auto& generic{ plan.add<GenericObserver>() };
            auto& local{ plan.add<LocalObserver>() };
            auto& limit{ plan.add<control::StepLimit>(10) };
            static_assert(std::same_as<decltype(generic), GenericObserver<First>&>);
            static_assert(std::same_as<decltype(limit), control::StepLimit<First>&>);

            ut::expect(plan.size() == 3u);
            ut::expect(plan.find<GenericObserver>() == &generic);
            ut::expect(plan.find<GenericObserver<First>>() == &generic);
            ut::expect(&plan.get<LocalObserver>() == &local);
            ut::expect(&plan.get<control::StepLimit>() == &limit);
            ut::expect(&plan.get<control::StepLimit<First>>() == &limit);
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

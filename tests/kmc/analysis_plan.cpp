#include "kmc/analysis_plan.h"

#include <boost/ut.hpp>
#include <concepts>
#include <utility>

namespace ut = boost::ut;
using namespace boost::ut::literals;

namespace
{
    struct State {};
    struct OtherState {};

    struct FirstModel { using ConfigurationType = State; };
    struct SecondModel { using ConfigurationType = State; };
    struct OtherModel { using ConfigurationType = OtherState; };

    struct GenericObserver : kmc::Observer
    {
        std::string_view name() const override { return "generic"; }
    };

    struct StateObserver : GenericObserver
    {
        using ConfigurationType = State;
    };

    struct ModelObserver : GenericObserver
    {
        using ModelType = FirstModel;
    };

    struct BothRequirements : GenericObserver
    {
        using ModelType = FirstModel;
        using ConfigurationType = OtherState;
    };

    template <class Plan, class Observer>
    concept CanAdd = requires(Plan& plan) { plan.template add<Observer>(); };

    using FirstPlan = kmc::AnalysisPlan<FirstModel>;
    using SecondPlan = kmc::AnalysisPlan<SecondModel>;
    using OtherPlan = kmc::AnalysisPlan<OtherModel>;

    static_assert(CanAdd<FirstPlan, GenericObserver>);
    static_assert(CanAdd<SecondPlan, GenericObserver>);
    static_assert(CanAdd<OtherPlan, GenericObserver>);

    static_assert(CanAdd<FirstPlan, StateObserver>);
    static_assert(CanAdd<SecondPlan, StateObserver>);
    static_assert(not CanAdd<OtherPlan, StateObserver>);

    static_assert(CanAdd<FirstPlan, ModelObserver>);
    static_assert(not CanAdd<SecondPlan, ModelObserver>);
    static_assert(not CanAdd<OtherPlan, ModelObserver>);
    static_assert(not CanAdd<FirstPlan, BothRequirements>);

    static_assert(not CanAdd<FirstPlan, int>);
    static_assert(std::same_as<FirstPlan::SimulationType, kmc::RejectionTreeSimulation<FirstModel>>);

    ut::suite<"kmc.analysis_plan"> tests = [] {
        "compatible observers retain heterogeneous storage and typed lookup"_test = [] {
            FirstPlan plan;
            auto& generic{ plan.add<GenericObserver>() };
            auto& state{ plan.add<StateObserver>() };
            auto& model{ plan.add<ModelObserver>() };

            ut::expect(plan.size() == 3u);
            ut::expect(plan.find<GenericObserver>() == &generic);
            ut::expect(plan.find<StateObserver>() == &state);
            ut::expect(&plan.get<ModelObserver>() == &model);
            ut::expect(plan.status() == FirstPlan::Status::created);
        };

        "configuration requirements do not restrict unrelated model types"_test = [] {
            SecondPlan plan;
            auto& observer{ plan.add<StateObserver>() };
            ut::expect(plan.find<StateObserver>() == &observer);
            ut::expect(plan.size() == 1u);
        };
    };
}

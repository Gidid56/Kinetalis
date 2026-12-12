#pragma once
#include "simulation/observer.h"
#include "physics/quantities.h"

namespace metropolis
{
    // Optional model-typed event subscription. The state is the configuration
    // before an accepted move; the proposal is the transition to be applied.
    template <class Model_>
    class EventObserver
    {
    public:
        using RequiredEventObserver = EventObserver<Model_>;
        virtual ~EventObserver() = default;

        virtual void observe_accepted(typename Model_::Microstate const&,
            typename Model_::Proposal const&, physics::quantity::Energy) = 0;
    };

    template <class Simulation_>
    class Observer : public simulation::Observer<Simulation_>,
        public EventObserver<typename Simulation_::Model>
    {};
}

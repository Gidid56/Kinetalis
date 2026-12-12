#include "catalysis/setups/setups.h"
#include "catalysis/analysis/plans.h"
#include "simulation/limit.h"
#include <boost/ut.hpp>

namespace ut = boost::ut;
using namespace boost::ut::literals;
using namespace physics::unit::literals;

namespace
{
    using namespace studies::catalysis;

    ut::suite<"catalysis.model"> tests = [] {
        "square surface and vacant pair rates"_test = [] {
            auto setup{setups::oxidation(Kinetics{2_Hz, 3_Hz, 10_Hz}, setups::square(2400_pm, 400_pm))};
            Simulation simulation{setup};
            auto const& state{simulation.microstate()};
            ut::expect(state.size() == std::size_t{36});
            for (auto site : state.sites())
                ut::expect(site.max_neighbors() == std::size_t{4});
            // One CO slot per site and two undirected O2 pairs per site.
            ut::expect(simulation.rate_tree().rate_sum() == state.size() * 8_Hz);
            auto plan{analysis::plans::basic({})};
            plan.add<simulation::limit::Steps>().set_limit(100);
            simulation.run(plan);
            ut::expect(simulation.step() > 0u);
            ut::expect(simulation.rejections() == 0u);
            ut::expect(state.count(co) + state.count(oxygen) + state.count(vacant) == state.size());
        };

        "elementary events change the intended sites"_test = [] {
            auto setup{setups::oxidation()};
            simulation::RNG rng;
            auto state{setup.create_microstate(rng)};
            auto const source{state.site(0)};
            auto const target{state.geometry().neighbors(0).front()};
            const kmc::event::Location pair{source.index(), target};
            process::OxygenAdsorption adsorption;
            ut::expect(adsorption.is_candidate(source));
            ut::expect(adsorption.is_candidate(pair, state));
            ut::expect(not adsorption.is_candidate(kmc::event::Location{target, source.index()}, state));
            adsorption.execute(pair, state);
            ut::expect(state.species(source.index()) == oxygen);
            ut::expect(state.species(target) == oxygen);
            state.set_species(source.index(), vacant);
            process::COAdsorption{}.execute(kmc::event::Location{source.index()}, state);
            ut::expect(state.species(source.index()) == co);
            process::Oxidation oxidation;
            ut::expect(oxidation.is_candidate(source));
            ut::expect(oxidation.is_candidate(pair, state));
            oxidation.execute(pair, state);
            ut::expect(state.species(source.index()) == vacant);
            ut::expect(state.species(target) == vacant);
        };

        "gallery uses all predefined species with no active rates"_test = [] {
            Simulation simulation{setups::demonstration()};
            auto const& state{simulation.microstate()};
            ut::expect(state.species_table().size() == std::size_t{10});
            for (SpeciesId id{1}; id <= state.species_table().size(); ++id)
                ut::expect(state.count(id) > std::size_t{0});
            ut::expect(simulation.rate_tree().rate_sum() == 0_Hz);
            auto plan{analysis::plans::demonstration({})};
            ut::expect(simulation.run(plan) == simulation::Status::exhausted);
        };
    };
}

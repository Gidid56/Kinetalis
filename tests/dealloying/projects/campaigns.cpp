#include "dealloying/projects/film_detachment/campaigns.h"
#include "dealloying/projects/nanorod/campaigns.h"
#include "dealloying/projects/monolayer/campaigns.h"
#include "dealloying/projects/monolayer/cluster_distribution.h"
#include "dealloying/projects/ternary/campaigns.h"
#include "kmc/simulation.h"
#include "kmc/analysis_plan.h"
#include "output/composition_profile.h"
#include "output/diagnostics.h"
#include <boost/ut.hpp>
#include <array>
#include <cmath>
#include <ranges>
#include <algorithm>
#include <optional>
#include <vector>

namespace ut = boost::ut;
using namespace boost::ut::literals;
using namespace physics::unit::literals;

namespace
{
    using namespace studies::dealloying::projects;
    using enum chemistry::Element;

    std::size_t count(Lattice const& lattice, chemistry::Element element)
    {
        return std::ranges::count_if(lattice.sites(),
            [element](auto const& site) { return site.element() == element; });
    }

    ut::suite<"dealloying.project_campaigns"> campaign_tests = [] {
        "publication and rod campaign matrices are defined"_test = [] {
            const auto uniform{film_detachment::uniform_film()};
            ut::expect(uniform.setups.size() == 1u);
            ut::expect(uniform.replicate_count == 100u);
            auto plan{uniform.analysis_plan({})};
            ut::expect(plan.find<output::CompositionProfile>() != nullptr);
            ut::expect(film_detachment::pillar().setups.size() == 1u);
            ut::expect(film_detachment::composition_profiles().setups.size() == 4u);
            ut::expect(film_detachment::decay_length_scan().setups.size() == 5u);
            ut::expect(nanorod::size_scan().setups.size() == 12u);
            ut::expect(nanorod::junction_scan().setups.size() == 12u);
            ut::expect(monolayer::dealloying().setups.size() == 4u);
            ut::expect(monolayer::coarsening().setups.size() == 1u);
            ut::expect(ternary::dealloying().setups.size() == 1u);
        };

        "monolayer lattice gas conserves Au, fixes Pt and confines hops to one plane"_test = [] {
            if constexpr (not lattice::element_specific_neighbors)
            {
                auto setup{monolayer::gas(25,4_nm)};
                setup.seed = simulation::Seed{1,2,3,4,5,6,7,8};
                kmc::RejectionTreeSimulation<monolayer::Model> sim{setup};
                const auto& crystal{sim.lattice()};
                const auto gold{count(crystal,Au)};
                const auto platinum{count(crystal,Pt)};
                ut::expect(gold > 0u and platinum > 0u);
                std::vector<lattice::Index> support;
                std::optional<double> plane;
                for (auto const& site : crystal.sites())
                {
                    if (site.element() == Pt)
                        support.push_back(site.index());
                    if (site.element() == Au)
                        plane = site.position().z().value();
                }
                kmc::AnalysisPlan plan;
                auto& distribution{plan.add<monolayer::ClusterDistribution>()};
                plan.add<control::StepLimit>(100);
                sim.run(plan);
                ut::expect(sim.step() == 100u);
                ut::expect(count(lattice,Au) == gold);
                ut::expect(count(lattice,Pt) == platinum);
                for (auto index : support)
                    ut::expect(crystal.sites()[index].element() == Pt);
                if (plane)
                    for (auto const& site : crystal.sites())
                        if (site.element() == Au)
                            ut::expect(std::abs(site.position().z().value()-*plane) <=
                                lattice::epsilon::length.value());
                std::size_t atoms{};
                for (auto [size,clusters] : distribution.histogram())
                    atoms += size*clusters;
                ut::expect(atoms == gold);
            }
        };

        "full monolayer is one periodic Au component"_test = [] {
            if constexpr (not lattice::element_specific_neighbors)
            {
                auto setup{monolayer::gas(100,4_nm)};
                kmc::RejectionTreeSimulation<monolayer::Model> sim{setup};
                const auto histogram{monolayer::cluster_histogram(sim.lattice())};
                ut::expect(histogram.size() == 1u);
                if (histogram.size() == 1u)
                {
                    ut::expect(histogram.begin()->first == count(sim.lattice(),Au));
                    ut::expect(histogram.begin()->second == 1u);
                }
            }
        };

        "ternary particle retains Au and supports both dissolution species"_test = [] {
            auto setup{ternary::nanoparticle(chemistry::Composition{{Ag,37},{Cu,38},{Au,25}},
                1.1_V,2_nm)};
            setup.seed = simulation::Seed{1,2,3,4,5,6,7,8};
            kmc::RejectionTreeSimulation<ternary::Model> sim{setup};
            auto const& crystal{sim.lattice()};
            auto const ag{count(crystal,Ag)}, cu{count(crystal,Cu)}, au{count(lattice,Au)};
            ut::expect(ag > 0u and cu > 0u and au > 0u);
            auto const& rule{sim.model().processes().get<ternary::Dissolution>()};
            bool silver_candidate{}, copper_candidate{};
            for (auto const& site : crystal.sites())
            {
                const bool expected{(site.element() == Ag or site.element() == Cu) and
                    site.coordination() <= rule.max_coordination};
                ut::expect(rule.is_candidate(site) == expected);
                silver_candidate |= expected and site.element() == Ag;
                copper_candidate |= expected and site.element() == Cu;
            }
            ut::expect(silver_candidate and copper_candidate);
            kmc::AnalysisPlan plan;
            plan.add<control::StepLimit>(100);
            sim.run(plan);
            ut::expect(sim.step() > 0u);
            ut::expect(count(lattice,Au) == au);
            ut::expect(count(crystal,Ag) <= ag and count(crystal,Cu) <= cu);
            ut::expect(count(crystal,Ag)+count(crystal,Cu) < ag+cu);
        };
    };
}

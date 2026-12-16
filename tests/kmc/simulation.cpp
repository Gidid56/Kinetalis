#include "../support/simulation_fixture.h"
#include "simulation/limits.h"
#include <boost/ut.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <concepts>
#include <limits>
#include <stdexcept>
#include <utility>
#include <vector>

namespace ut = boost::ut;
using namespace boost::ut::literals;
using namespace physics::unit::literals;

namespace
{
    using namespace kmc;
    using namespace test::simulation_fixture;

    template <class T_>
    concept IsLatticeMutable = requires(T_& simulation) { simulation.mutable_lattice(); };

    static_assert(std::ranges::random_access_range<decltype(std::declval<Elements const&>().sites())>);
    static_assert(std::ranges::sized_range<decltype(std::declval<Elements const&>().sites())>);
    static_assert(std::same_as<std::ranges::range_difference_t<decltype(std::declval<Elements const&>().sites())>, std::ptrdiff_t>);
    static_assert(not IsLatticeMutable<TestSimulation>);
    static_assert(std::same_as<decltype(std::declval<TestSimulation&>().model()), TestModel const&>);
    static_assert(std::same_as<decltype(std::declval<TestSimulation&>().rate_tree()), rate_tree::Interface const&>);
    static_assert(std::same_as<decltype(std::declval<TestSimulation&>().microstate()), Elements const&>);
    static_assert(std::same_as<decltype(std::declval<TestSimulation&>().rng()), simulation::RNG const&>);

    // Exact binary rates isolate classification/storage equivalence from the
    // intentional rounding change between multiplication and repeated addition.
    struct ExactKinetics : TestKinetics
    {
        Rate rate(Descriptor const& descriptor) const
        {
            return descriptor.event == Category::dissolution ? 4_Hz : 1_Hz;
        }
    };

    struct LocationKinetics : ExactKinetics
    {
        static constexpr auto classification{ Classification::location };

        Descriptor classify(auto const& process, event::Location const& location, Elements const& crystal) const
        {
            return TestKinetics::classify(process, crystal.site(location.source()));
        }
    };

    template <bool mixed>
    struct ShellKinetics : TestKinetics
    {
        template <class Process_>
        static constexpr std::size_t rate_invalidation_hops{
            mixed and Process_::category == Category::dissolution ? 1u : 2u};

        std::size_t* dissolution_classifications{};

        Descriptor classify(auto const& process, Elements::Site const& source) const
        {
            if (dissolution_classifications and process.category == Category::dissolution)
                ++*dissolution_classifications;
            return TestKinetics::classify(process, source);
        }
    };

    static_assert(TestModel::invalidation_hops == 1 and TestModel::uniform_invalidation);
    static_assert(TwoHopModel::invalidation_hops == 2 and TwoHopModel::uniform_invalidation);

    ut::suite<"kmc.simulation"> tests = [] {
        "setup realizes independent microstates with shared geometry"_test = [] {
            auto setup{ make_setup() };
            setup.initialize = [](lattice::SharedGeometry geometry, simulation::RNG& rng) {
                Elements crystal{ std::move(geometry) };
                crystal.fill(rng, chemistry::Composition{{Element::Ag, physics::Fraction{0.5}},
                    {Element::Au, physics::Fraction{0.5}}});
                return crystal;
            };
            auto geometry{setup.create_geometry()};
            simulation::RNG first_rng{ *setup.seed }, second_rng{ *setup.seed };
            auto first{ setup.create_microstate(first_rng, geometry) };
            auto second{ setup.create_microstate(second_rng, geometry) };
            ut::expect(&first.geometry() == &second.geometry());
            ut::expect(first_rng.state() == second_rng.state());
            for (auto site : first.sites())
                ut::expect(site.element() == second.element(site.index()));
            const auto previous{ second.element(0) };
            first.set_element(0, Element::none);
            ut::expect(second.element(0) == previous);
        };

        "setup rejects incomplete initialization and substituted geometry"_test = [] {
            auto setup{ make_setup() };
            simulation::RNG rng{ *setup.seed };
            auto incomplete{ setup };
            incomplete.geometry.reset();
            ut::expect(ut::throws<std::logic_error>([&] {
                (void)incomplete.create_microstate(rng);
            }));
            incomplete.geometry.emplace(*setup.geometry);
            incomplete.initialize = {};
            ut::expect(ut::throws<std::logic_error>([&] {
                (void)incomplete.create_microstate(rng);
            }));
            setup.initialize = [specification = *setup.geometry](lattice::SharedGeometry, simulation::RNG&) {
                return Elements{ specification };
            };
            ut::expect(ut::throws<std::logic_error>([&] {
                (void)setup.create_microstate(rng);
            }));
        };

        "event locations preserve native-width site indices"_test = [] {
            using lattice::Index;
            const auto high{std::numeric_limits<Index>::max() - Index{1}};
            const event::Location location{high, high - Index{1}};
            ut::expect(location.source() == high);
            ut::expect(location.sites()[1] == high - Index{1});
        };

        "event records own their site-index storage"_test = [] {
            auto setup{ make_setup() };
            TestSimulation simulation{ setup };
            auto lattice{ simulation.microstate() };
            auto first{ lattice.site(0).index() };
            auto second{ lattice.site(1).index() };

            event::Record site_record{ event::Location{ first }, ProcessId{1}, false, 65537 };
            ut::expect(ut::eq(site_record.sites().size(), std::size_t{ 1 }));
            ut::expect(site_record.sites()[0] == first);
            ut::expect(site_record.process == ProcessId{1});
            ut::expect(ut::eq(site_record.class_key, RateClassKey{ 65537 }));

            auto site_copy{ site_record };
            ut::expect(site_copy.sites().data() != site_record.sites().data())
                << "a record copy owns its own index storage";
            ut::expect(ut::eq(site_copy.sites().size(), std::size_t{ 1 }));
            ut::expect(site_copy.sites()[0] == first);
            ut::expect(ut::eq(site_copy.class_key, site_record.class_key));

            std::array<lattice::Index, 2> const cluster{ first, second };
            event::Record cluster_record{ event::Location{ cluster[0], cluster[1] }, ProcessId{2}, false, 65538 };
            ut::expect(ut::eq(cluster_record.sites().size(), std::size_t{ 2 }));
            ut::expect(cluster_record.sites()[0] == first);
            ut::expect(cluster_record.sites()[1] == second);
            ut::expect(cluster_record.process == ProcessId{2});
            ut::expect(ut::eq(cluster_record.class_key, RateClassKey{ 65538 }));
            ut::expect(std::ranges::equal(cluster_record.sites(), cluster));

            auto cluster_copy{ cluster_record };
            ut::expect(cluster_copy.sites().data() != cluster_record.sites().data())
                << "a cluster record copy owns its own index storage";
            ut::expect(std::ranges::equal(cluster_copy.sites(), cluster));
            ut::expect(ut::eq(cluster_copy.class_key, cluster_record.class_key));

            auto cluster_move{ std::move(cluster_copy) };
            ut::expect(ut::eq(cluster_move.sites().size(), std::size_t{ 2 }));
            ut::expect(cluster_move.sites().data() != cluster_record.sites().data());
            ut::expect(cluster_move.sites()[0] == first);
            ut::expect(cluster_move.sites()[1] == second);
            ut::expect(ut::eq(cluster_move.class_key, cluster_record.class_key));
        };

        "site and cluster processes execute lattice changes"_test = [] {
            auto setup{ make_setup() };
            TestSimulation simulation{ setup };
            auto lattice{ simulation.microstate() };
            SiteRule site_rule;
            ClusterRule cluster_rule;

            auto sites{ lattice.sites() };
            auto source_it{ std::ranges::find_if(sites, [&](Site const& site) {
                return site_rule.is_candidate(site);
            }) };
            ut::expect(source_it != sites.end()) << "site candidate exists";
            if (source_it == sites.end())
                return;

            auto source_site{ *source_it };
            auto const atoms_before{ lattice.number_atoms() };
            site_rule.execute(std::array{ lattice.geometry().neighbors(source_site.index()) }, lattice);
            ut::expect(source_site.is_vacant());
            ut::expect(ut::eq(lattice.number_atoms(), atoms_before - 1));

            std::optional<event::Location> location;
            for (auto site : lattice.sites())
            {
                if (not cluster_rule.is_candidate(site))
                    continue;
                for (auto neighbor : lattice.neighbors(site))
                {
                    event::Location candidate{ site.index(), neighbor.index() };
                    if (kmc::is_location_candidate(cluster_rule, candidate, lattice))
                    {
                        location = candidate;
                        break;
                    }
                }
                if (location)
                    break;
            }
            ut::expect(location.has_value());
            if (not location)
                return;
            auto source{ lattice.site(location->source()) };
            auto destination{ lattice.site(location->sites()[1]) };
            auto element{ source.element() };
            auto const atoms_before_move{ lattice.number_atoms() };
            cluster_rule.execute(std::array{ lattice.geometry().neighbors(location->source()),
                lattice.geometry().neighbors(location->sites()[1]) }, lattice);
            ut::expect(source.is_vacant());
            ut::expect(destination.element() == element);
            ut::expect(ut::eq(lattice.number_atoms(), atoms_before_move));
        };

        "shell traversal reuses expanded neighborhoods and preserves update order"_test = [] {
            auto geometry{ make_setup<TwoHopKinetics>().create_geometry() };
            const auto first{ geometry->neighbors(0) };
            const auto second{ geometry->neighbors(first[0]) };
            // Include an overlapping endpoint to verify deduplication.
            const std::array endpoints{ first, second, first };
            std::vector<lattice::Index> expected;
            std::vector<bool> seen(geometry->size());
            auto add = [&](lattice::Index index) {
                if (not seen[index])
                {
                    seen[index] = true;
                    expected.push_back(index);
                }
            };
            for (auto const& endpoint : endpoints)
                add(endpoint.index());
            const auto end0{ expected.size() };
            for (auto const& endpoint : endpoints)
                for (auto neighbor : endpoint)
                    add(neighbor);
            const auto end1{ expected.size() };
            for (auto i{ end0 }; i < end1; ++i)
                for (auto neighbor : geometry->neighbors(expected[i]))
                    add(neighbor);

            AffectedSites affected;
            affected.resize(geometry->size());
            auto check = [&]<bool uniform, bool partial>() {
                affected.clear();
                auto order{ expected };
                if constexpr (partial)
                {
                    order.clear();
                    order.insert(order.end(), expected.begin() + end1, expected.end());
                    order.insert(order.end(), expected.begin() + end0, expected.begin() + end1);
                    order.insert(order.end(), expected.begin(), expected.begin() + end0);
                }
                std::vector<lattice::Index> visited;
                auto update = [&]<std::size_t shell>(lattice::Index index,
                    lattice::Neighborhood const* resolved) {
                    visited.push_back(index);
                    const auto position{ std::ranges::find(expected, index) - expected.begin() };
                    const auto expected_shell{ position < end0 ? 0u : position < end1 ? 1u : 2u };
                    ut::expect(shell == (uniform ? 0u : expected_shell));
                    ut::expect((resolved != nullptr) == (expected_shell < 2));
                    if (resolved)
                    {
                        ut::expect(resolved->index() == index);
                        ut::expect(std::ranges::equal(*resolved, geometry->neighbors(index)));
                    }
                    if constexpr (not partial)
                        affected.release(index);
                };
                affected.visit<2, uniform, partial>(endpoints, *geometry, update);
                ut::expect(visited == order);
                for (auto index : expected)
                    ut::expect(not affected.contains(index));
            };
            check.template operator()<true, false>();
            check.template operator()<false, false>();
            check.template operator()<false, true>();
        };

        "two-hop invalidation recalculates exactly two neighbor shells"_test = [] {
            std::vector<std::size_t> source_checks;
            auto setup{ make_setup<TwoHopKinetics>() };
            setup.model.processes().get<ClusterRule>().enabled = false;
            setup.model.processes().get<SiteRule>().source_checks = &source_checks;
            // Construct a guaranteed accepted event independently of site ordering.
            setup.initialize = [](lattice::SharedGeometry geometry, simulation::RNG&) {
                Elements crystal{std::move(geometry)};
                crystal.fill(Element::Au);
                crystal.set_element(0, Element::Ag);
                auto neighbors{crystal.geometry().neighbors(0)};
                for (std::size_t i{}; i < 5; ++i)
                    crystal.set_element(neighbors[i], Element::none);
                return crystal;
            };

            TwoHopSimulation simulation{ setup };
            auto const& lattice{ simulation.microstate() };
            source_checks.resize(lattice.sites().size());
            ut::expect(not simulation.model().processes().get<ClusterRule>().enabled)
                << "disabled diffusion remains disabled in copied model";
            static_assert(TwoHopKinetics::invalidation_hops == 2);

            simulation::AnalysisPlan<kmc::Simulation<TwoHopModel>> plan;
            auto& observer{ plan.add<FirstAcceptedObserver>() };
            plan.add<simulation::limit::Rejections>().set_limit(4096);
            auto const status{ simulation.run(plan) };
            ut::expect(not plan.get<simulation::limit::Rejections>().stop_requested(simulation));

            ut::expect(status == simulation::Status::analysed);
            ut::expect(observer.accepted());
            if (not observer.accepted())
                return;
            ut::expect(ut::eq(simulation.step(), simulation::Step{ 1 }));
            std::vector<bool> expected(lattice.sites().size());
            auto source{ lattice.site(observer.source_index()) };
            expected[source.index()] = true;
            for (auto first : lattice.neighbors(source))
            {
                expected[first.index()] = true;
                for (auto second : lattice.neighbors(first))
                    expected[second.index()] = true;
            }

            auto beyond_first_shell{ false };
            for (std::size_t index{}; index < expected.size(); ++index)
            {
                ut::expect(ut::eq(source_checks[index], static_cast<std::size_t>(expected[index])))
                    << "each affected source is classified once";
                const bool visited{ source_checks[index] != 0 };
                ut::expect(ut::eq(visited, expected[index]))
                    << "two-hop visit at source " << index;
                ut::expect(not simulation.site_update_queued(static_cast<lattice::Index>(index)))
                    << "site-update queue flag cleared after second pass at source " << index;

                if (expected[index] and index != source.index())
                {
                    const auto is_first_neighbor{ std::ranges::any_of(
                        lattice.neighbors(source),
                        [index](auto site) { return site.index() == index; }) };
                    beyond_first_shell |= not is_first_neighbor;
                }
            }
            ut::expect(beyond_first_shell) << "second shell contains additional sites";
            expect_reference_state(simulation, setup.model.processes(), simulation.step());
        };

        "two-hop incremental updates match full reconstruction"_test = [] {
            auto setup{ make_setup<TwoHopKinetics>() };
            TwoHopSimulation simulation{ setup };
            simulation::AnalysisPlan<kmc::Simulation<TwoHopModel>> plan;
            auto& checker{ plan.add<CheckingObserverT<TwoHopSimulation>>(
                40, setup.model.processes()) };
            plan.add<simulation::limit::Rejections>().set_limit(4096);
            const auto status{ simulation.run(plan) };
            ut::expect(not plan.get<simulation::limit::Rejections>().stop_requested(simulation));
            ut::expect(status == simulation::Status::analysed);
            ut::expect(ut::eq(simulation.step(), simulation::Step{ 40 }));
            ut::expect(ut::eq(checker.last_step(), simulation.step()));
        };

        "static kinetic-class cache is lazy and only contains encountered classes"_test = [] {
            auto setup{ make_setup() };
            setup.model.processes().get<SiteRule>().enabled = false;
            setup.model.processes().get<ClusterRule>().enabled = false;
            TestSimulation simulation{ setup };

            auto const& classes{ simulation.kinetics().kinetic_classes() };
            ut::expect(ut::eq(classes.size(), simulation.model().kinetics().number_keys()));
            ut::expect(ut::eq(simulation.class_counts().size(), classes.size()));
            for (auto const& kinetic_class : classes)
            {
                ut::expect(not kinetic_class.is_initialized())
                    << "unused class stays uninitialized";
                ut::expect(kinetic_class.rate == Rate{}) << "unused class has zero rate";
            }
        };

        "static kinetic-class cache initializes encountered events only once"_test = [] {
            auto setup{ make_setup() };
            TestSimulation simulation{ setup };
            auto const& classes{ simulation.kinetics().kinetic_classes() };

            std::size_t initialized{};
            auto const* model{ &simulation.model().kinetics() };
            ut::expect(model != nullptr);
            for (std::size_t i{}; i < classes.size(); ++i)
                if (classes[i].is_initialized())
                {
                    ++initialized;
                    ut::expect(ut::eq(static_cast<std::size_t>(
                        ModelBase::static_key(model->descriptor(static_cast<RateClassKey>(i)))), i))
                        << "cached class owns its key";
                    ut::expect(classes[i].rate == simulation.model().kinetics().rate(model->descriptor(static_cast<RateClassKey>(i))))
                        << "cached rate matches model";
                }
                else
                    ut::expect(classes[i].rate == Rate{})
                        << "uninitialized rate remains zero";
            ut::expect(ut::that % initialized > 0) << "at least one class created";

            expect_reference_state(simulation, setup.model.processes(), 0);
        };

        "static kinetic-class keys must distinguish different kinetic classes"_test = [] {
            Descriptor const silver{ Category::dissolution, Element::Ag, 5 };
            Descriptor const gold{ Category::dissolution, Element::Au, 5 };
            ut::expect(silver != gold);
            ut::expect(ModelBase::static_key(silver) != ModelBase::static_key(gold))
                << "the static key encodes the complete descriptor";
        };

        "distinct dissolution descriptors register independently"_test = [] {
            auto setup{ make_setup() };
            setup.model.processes().get<SiteRule>().allow_gold = true;
            setup.model.processes().get<ClusterRule>().enabled = false;

            // Give Au and Ag source sites the same coordination and ensure
            // their dissolution classes retain distinct keys.
            setup.initialize = [](lattice::SharedGeometry geometry, simulation::RNG&) {
                Elements crystal{ std::move(geometry) };
                crystal.fill(Element::Au);
                auto vacancy{ crystal.site(0) };
                auto silver{ *crystal.neighbors(vacancy).begin() };
                crystal.set_element(vacancy.index(), Element::none);
                crystal.set_element(silver.index(), Element::Ag);
                return crystal;
            };

            TestSimulation simulation{ setup };
            auto const silver{ ModelBase::static_key(Descriptor{
                Category::dissolution, Element::Ag, 11 }) };
            auto const gold{ ModelBase::static_key(Descriptor{
                Category::dissolution, Element::Au, 11 }) };
            ut::expect(silver != gold);
            ut::expect(simulation.kinetics().kinetic_classes()[silver].is_initialized());
            ut::expect(simulation.kinetics().kinetic_classes()[gold].is_initialized());
        };

        "no active events exhausts without selecting an event"_test = [] {
            auto setup{ make_setup() };
            setup.model.processes().get<SiteRule>().enabled = false;
            setup.model.processes().get<ClusterRule>().enabled = false;
            TestSimulation simulation{ setup };
            expect_reference_state(simulation, setup.model.processes(), 0);
            ut::expect(ut::eq(simulation.rate_tree().rate_sum().value(), 0.0));
            simulation::AnalysisPlan<kmc::Simulation<TestModel>> plan;
            ut::expect(simulation.run(plan) == simulation::Status::exhausted);
            ut::expect(ut::eq(simulation.step(), simulation::Step{}));
            static_assert(std::same_as<decltype(simulation.rejection_fraction()), physics::Fraction>);
            ut::expect(ut::eq(simulation.rejection_fraction().value(), 0.0));
        };

        "class populations are enabled on demand and rebuilt when resuming"_test = [] {
            auto setup{ make_setup() };
            TestSimulation simulation{ setup };

            ut::expect(not simulation.class_counts_enabled());
            for (auto const count : simulation.class_counts())
                ut::expect(ut::eq(count, std::size_t{}));

            simulation::AnalysisPlan<kmc::Simulation<TestModel>> plain;
            plain.add<simulation::limit::Steps>().set_limit(15);
            plain.add<simulation::limit::Rejections>().set_limit(4096);
            ut::expect(simulation.run(plain) == simulation::Status::analysed);
            ut::expect(not plain.get<simulation::limit::Rejections>().stop_requested(simulation));
            ut::expect(ut::eq(simulation.step(), simulation::Step{ 15 }));
            ut::expect(not simulation.class_counts_enabled());
            for (auto const count : simulation.class_counts())
                ut::expect(ut::eq(count, std::size_t{}));

            auto const keys_before{ logical_slot_keys(simulation) };
            auto const rate_before{ simulation.rate_tree().rate_sum() };

            simulation::AnalysisPlan<kmc::Simulation<TestModel>> counting;
            counting.add<StopWithoutStepping>(true);
            ut::expect(kmc::requires_class_counts(counting));
            ut::expect(simulation.run(counting) == simulation::Status::analysed);
            ut::expect(simulation.class_counts_enabled());
            expect_reference_state(simulation, setup.model.processes(), simulation.step());
            ut::expect(logical_slot_keys(simulation) == keys_before);
            ut::expect(simulation.rate_tree().rate_sum() == rate_before);

            simulation::AnalysisPlan<kmc::Simulation<TestModel>> no_counting;
            no_counting.add<StopWithoutStepping>(false);
            ut::expect(not kmc::requires_class_counts(no_counting));
            ut::expect(simulation.run(no_counting) == simulation::Status::analysed);
            ut::expect(not simulation.class_counts_enabled());
            for (auto const count : simulation.class_counts())
                ut::expect(ut::eq(count, std::size_t{}));
            ut::expect(logical_slot_keys(simulation) == keys_before);
            ut::expect(simulation.rate_tree().rate_sum() == rate_before);

            simulation::AnalysisPlan<kmc::Simulation<TestModel>> counting_again;
            counting_again.add<StopWithoutStepping>(true);
            ut::expect(simulation.run(counting_again) == simulation::Status::analysed);
            expect_reference_state(simulation, setup.model.processes(), simulation.step());

            // Reconfigure an already populated catalogue without taking a step.
            for (auto process : {ProcessId{1}, ProcessId{2}})
            {
                TestSimulation::AnalysisPlan selective;
                selective.add<StopWithoutStepping>(true, process);
                ut::expect(kmc::requires_class_counts(selective));
                ut::expect(simulation.run(selective) == simulation::Status::analysed);
                ut::expect(simulation.class_counts_enabled(process));
                ut::expect(not simulation.class_counts_enabled(ProcessId{3} - process));
                expect_reference_state(simulation, setup.model.processes(), simulation.step());
            }

            // Independent observer subscriptions are combined by union.
            TestSimulation::AnalysisPlan combined;
            combined.add<StopWithoutStepping>(true, ProcessId{1});
            combined.add<TrackClassCounts>();
            ut::expect(simulation.run(combined) == simulation::Status::analysed);
            ut::expect(simulation.class_counts_enabled(1));
            ut::expect(simulation.class_counts_enabled(2));
            expect_reference_state(simulation, setup.model.processes(), simulation.step());
            ut::expect(logical_slot_keys(simulation) == keys_before);
            ut::expect(simulation.rate_tree().rate_sum() == rate_before);
        };

        "changed class keys contain exactly the net population changes"_test = [] {
            struct Verify : kmc::Observer<TestSimulation>
            {
                TestSimulation const* sim{};
                std::vector<std::size_t> before;
                std::size_t events{};
                std::string_view name() const override { return "verify_class_changes"; }
                bool observes_snapshots() const override { return false; }
                bool observes_selected() const override { return true; }
                bool observes_processed() const override { return true; }
                explicit Verify(ProcessId process) : process_{process} {}
                ProcessId process_{};
                bool requires_class_counts(kmc::ProcessId id) const override
                {
                    return process_ == ProcessId{} or process_ == id;
                }
                void initialize(TestSimulation const& simulation) override { sim = &simulation; }
                void observe_selected(event::Record const& record) override
                {
                    if (record.outcome == event::Outcome::accepted)
                        before = sim->class_counts();
                }
                void observe_processed(event::Record const&) override
                {
                    auto const& counts{sim->class_counts()};
                    before.resize(counts.size(), 0);
                    std::vector<RateClassKey> expected;
                    for (std::size_t key{1}; key < counts.size(); ++key)
                        if (before[key] != counts[key])
                            expected.push_back(static_cast<RateClassKey>(key));
                    auto actual{sim->changed_class_keys()};
                    std::ranges::sort(actual);
                    ut::expect(actual == expected);
                    for (auto key : actual)
                        ut::expect(requires_class_counts(sim->kinetics().kinetic_classes()[key].process));
                    expect_reference_state(*sim, sim->model().processes(), sim->step());
                    ++events;
                }
            };
            auto setup{make_setup()};
            TestSimulation reference{setup};
            TestSimulation::AnalysisPlan plain;
            plain.add<simulation::limit::Steps>().set_limit(40);
            plain.add<simulation::limit::Rejections>().set_limit(4096);
            ut::expect(reference.run(plain) == simulation::Status::analysed);

            for (auto process : {ProcessId{0}, ProcessId{1}, ProcessId{2}})
            {
                TestSimulation simulation{setup};
                TestSimulation::AnalysisPlan plan;
                auto& verify{plan.add<Verify>(process)};
                plan.add<simulation::limit::Steps>().set_limit(40);
                plan.add<simulation::limit::Rejections>().set_limit(4096);
                ut::expect(simulation.run(plan) == simulation::Status::analysed);
                ut::expect(verify.events == 40u);
                for (ProcessId id{1}; id <= TestModel::Processes::process_count; ++id)
                    ut::expect(simulation.class_counts_enabled(id) ==
                        (process == ProcessId{} or process == id));
                ut::expect(simulation.time() == reference.time());
                ut::expect(simulation.attempts() == reference.attempts());
                ut::expect(simulation.rng().state() == reference.rng().state());
                ut::expect(logical_slot_keys(simulation) == logical_slot_keys(reference));
                for (auto site : simulation.microstate().sites())
                    ut::expect(site.element() == reference.microstate().element(site.index()));
            }
        };

        "initial static kinetic-class tables and block rates match a full reconstruction"_test = [] {
            auto setup{ make_setup() };
            TestSimulation simulation{ setup };
            expect_reference_state(simulation, setup.model.processes(), 0);
            ut::expect(ut::that % simulation.rate_tree().rate_sum().value() > 0.0)
                << "simulation has selectable events";
        };

        "reconstruction matches every accepted event and validates rejected selections"_test = [] {
            auto setup{ make_setup() };
            TestSimulation simulation{ setup };
            simulation::AnalysisPlan<kmc::Simulation<TestModel>> plan;
            auto& checker{ plan.add<CheckingObserver>(120, setup.model.processes()) };
            plan.add<simulation::limit::Rejections>().set_limit(4096);
            auto const status{ simulation.run(plan) };
            ut::expect(not plan.get<simulation::limit::Rejections>().stop_requested(simulation));
            ut::expect(status == simulation::Status::analysed) << "stopped at target step";
            ut::expect(ut::eq(simulation.step(), simulation::Step{ 120 }));
            ut::expect(ut::eq(checker.last_step(), simulation.step()));
            ut::expect(ut::eq(checker.processed_count(), std::size_t{ 120 }));
            ut::expect(ut::eq(checker.selected_count(),
                checker.processed_count() + checker.rejected_count()));
            ut::expect(ut::that % checker.site_selections() > 0) << "site events selected";
            ut::expect(ut::that % checker.cluster_selections() > 0) << "cluster events selected";
            ut::expect(ut::that % checker.rejected_count() > 0) << "rejection path exercised";
            ut::expect(ut::that % checker.accepted_site_events() > 0)
                << "site update path exercised";
            ut::expect(ut::that % checker.accepted_cluster_events() > 0)
                << "diffusion update path exercised";
        };

        "source and location classification preserve the trajectory for exact rates"_test = [] {
            using LocationModel = Model<Elements, LocationKinetics, TestProcesses>;
            kmc::Simulation<LocationModel> reference{ make_setup<LocationKinetics>() };
            using ExactModel = Model<Elements, ExactKinetics, TestProcesses>;
            using ExactSimulation = kmc::Simulation<ExactModel, simulation::Policy::memory>;
            ExactSimulation optimized{ make_setup<ExactKinetics>() };
            static_assert(ExactSimulation::slot_storage_bytes_per_site == 3 * sizeof(RateClassKey));
            static_assert(ExactSimulation::site_rate_cache_bytes_per_site == 0u);
            static_assert(kmc::Simulation<LocationModel>::slot_storage_bytes_per_site == 13 * sizeof(RateClassKey));
            static_assert(kmc::Simulation<LocationModel>::site_rate_cache_bytes_per_site == sizeof(Rate));
            expect_same_state(reference, optimized);

            simulation::AnalysisPlan<kmc::Simulation<LocationModel>> reference_plan;
            reference_plan.template add<simulation::limit::Steps>().set_limit(40);
            reference_plan.template add<simulation::limit::Rejections>().set_limit(4096);
            reference_plan.template add<TrackClassCounts>();
            ExactSimulation::AnalysisPlan optimized_plan;
            optimized_plan.add<simulation::limit::Steps>().set_limit(40);
            optimized_plan.add<simulation::limit::Rejections>().set_limit(4096);
            optimized_plan.add<TrackClassCounts>();

            ut::expect(reference.run(reference_plan) == simulation::Status::analysed);
            ut::expect(optimized.run(optimized_plan) == simulation::Status::analysed);
            ut::expect(reference.step() == simulation::Step{40});
            ut::expect(optimized.step() == simulation::Step{40});
            expect_same_state(reference, optimized);
        };

        "site rate caching is optional and preserves seeded trajectories"_test = [] {
            auto compare = []<class Kinetics_>() {
                using PhysicalModel = Model<Elements, Kinetics_, TestProcesses>;
                using Cached = kmc::Simulation<PhysicalModel, simulation::Policy::performance>;
                using Uncached = kmc::Simulation<PhysicalModel, simulation::Policy::memory>;
                static_assert(Cached::policy == simulation::Policy::performance);
                static_assert(Uncached::policy == simulation::Policy::memory);
                static_assert(Cached::site_rate_cache_bytes_per_site == sizeof(Rate));
                static_assert(Uncached::site_rate_cache_bytes_per_site == 0u);
                static_assert(Cached::slot_storage_bytes_per_site == Uncached::slot_storage_bytes_per_site);

                auto setup{make_setup<Kinetics_>()};
                auto geometry{setup.create_geometry()};
                Cached cached{setup, geometry};
                Uncached uncached{setup, geometry};
                expect_same_state(cached, uncached);

                for (simulation::Step target : { simulation::Step{1}, simulation::Step{20}, simulation::Step{120} })
                {
                    typename Cached::AnalysisPlan cached_plan;
                    cached_plan.template add<simulation::limit::Steps>().set_limit(target);
                    cached_plan.template add<simulation::limit::Rejections>().set_limit(4096);
                    cached_plan.template add<TrackClassCounts>();

                    typename Uncached::AnalysisPlan uncached_plan;
                    uncached_plan.template add<simulation::limit::Steps>().set_limit(target);
                    uncached_plan.template add<simulation::limit::Rejections>().set_limit(4096);
                    uncached_plan.template add<TrackClassCounts>();

                    ut::expect(cached.run(cached_plan) == simulation::Status::analysed);
                    ut::expect(uncached.run(uncached_plan) == simulation::Status::analysed);
                    ut::expect(cached.step() == target);
                    ut::expect(uncached.step() == target);
                    expect_same_state(cached, uncached);
                    expect_reference_state(uncached, uncached.model().processes(), target);
                }
            };
            compare.template operator()<TestKinetics>();
            compare.template operator()<LocationKinetics>();
        };

        "multi-source shell traversal deduplicates overlapping neighborhoods"_test = [] {
            std::vector<std::size_t> source_checks;
            auto setup{make_setup<TwoHopKinetics>()};
            setup.model.processes().get<SiteRule>().enabled = false;
            setup.model.processes().get<SiteRule>().source_checks = &source_checks;
            setup.model.processes().get<ClusterRule>().min_target_coordination = 0;
            TwoHopSimulation simulation{setup};
            auto const& state{simulation.microstate()};
            source_checks.resize(state.size());

            TwoHopSimulation::AnalysisPlan plan;
            auto& observer{plan.add<FirstAcceptedObserver>()};
            plan.add<simulation::limit::Rejections>().set_limit(4096);
            ut::expect(simulation.run(plan) == simulation::Status::analysed);
            ut::expect(observer.accepted());
            if (not observer.accepted()) return;
            const auto sites{observer.location().sites()};
            ut::expect(sites.size() == 2u);
            ut::expect(simulation.step() == 1u);

            std::vector<bool> expected(state.size());
            for (auto index : sites)
            {
                expected[index] = true;
                for (auto first : state.geometry().neighbors(index))
                {
                    expected[first] = true;
                    for (auto second : state.geometry().neighbors(first))
                        expected[second] = true;
                }
            }
            for (lattice::Index index{}; index < state.size(); ++index)
            {
                ut::expect(source_checks[index] == static_cast<std::size_t>(expected[index]));
                ut::expect(not simulation.site_update_queued(index));
                ut::expect(not simulation.block_update_queued(index));
            }
            expect_reference_state(simulation, simulation.model().processes(), simulation.step());
        };

        "process-specific shells preserve rates and avoid unaffected classification"_test = [] {
            using Uniform = ShellKinetics<false>;
            using Mixed = ShellKinetics<true>;
            using UniformModel = Model<Elements, Uniform, TestProcesses>;
            using MixedModel = Model<Elements, Mixed, TestProcesses>;
            using UniformSimulation = kmc::Simulation<UniformModel>;
            using MixedSimulation = kmc::Simulation<MixedModel>;
            static_assert(UniformModel::uniform_invalidation);
            static_assert(not MixedModel::uniform_invalidation);
            static_assert(MixedModel::invalidation_hops == 2);
            static_assert(kmc::invalidation_hops<Mixed, SiteRule>() == 1);
            static_assert(kmc::invalidation_hops<Mixed, ClusterRule>() == 2);

            std::size_t uniform_classifications{}, mixed_classifications{};
            auto uniform_setup{make_setup<Uniform>()};
            auto mixed_setup{make_setup<Mixed>()};
            uniform_setup.model.kinetics().dissolution_classifications = &uniform_classifications;
            mixed_setup.model.kinetics().dissolution_classifications = &mixed_classifications;
            auto geometry{uniform_setup.create_geometry()};
            UniformSimulation reference{uniform_setup, geometry};
            MixedSimulation optimized{mixed_setup, geometry};
            expect_same_state(reference, optimized);
            uniform_classifications = mixed_classifications = 0;

            for (simulation::Step target : {simulation::Step{1}, simulation::Step{20}, simulation::Step{120}})
            {
                UniformSimulation::AnalysisPlan reference_plan;
                reference_plan.add<simulation::limit::Steps>().set_limit(target);
                reference_plan.add<simulation::limit::Rejections>().set_limit(4096);
                reference_plan.add<TrackClassCounts>();
                MixedSimulation::AnalysisPlan optimized_plan;
                optimized_plan.add<simulation::limit::Steps>().set_limit(target);
                optimized_plan.add<simulation::limit::Rejections>().set_limit(4096);
                optimized_plan.add<TrackClassCounts>();

                ut::expect(reference.run(reference_plan) == simulation::Status::analysed);
                ut::expect(optimized.run(optimized_plan) == simulation::Status::analysed);
                ut::expect(optimized.step() == target);
                expect_same_state(reference, optimized);
                expect_reference_state(optimized, optimized.model().processes(), target);
            }
            ut::expect(mixed_classifications < uniform_classifications);
        };

        "fixed kinetic catalogue preserves the seeded trajectory and class populations"_test = [] {
            struct FixedKinetics : TestKinetics
            {
                static constexpr std::size_t number_keys() noexcept
                {
                    return 1 + 3 * elements.size() * max_coordination;
                }
            };
            using FixedModel = Model<Elements, FixedKinetics, TestProcesses>;
            using FixedSimulation = kmc::Simulation<FixedModel>;

            auto setup{make_setup()};
            auto geometry{setup.create_geometry()};
            TestSimulation reference{setup, geometry};
            FixedSimulation fixed{make_setup<FixedKinetics>(), geometry};

            TestSimulation::AnalysisPlan reference_plan;
            reference_plan.add<simulation::limit::Steps>().set_limit(120);
            reference_plan.add<TrackClassCounts>();
            reference_plan.add<simulation::limit::Rejections>().set_limit(4096);
            FixedSimulation::AnalysisPlan fixed_plan;
            fixed_plan.add<simulation::limit::Steps>().set_limit(120);
            fixed_plan.add<TrackClassCounts>();
            fixed_plan.add<simulation::limit::Rejections>().set_limit(4096);

            ut::expect(reference.run(reference_plan) == simulation::Status::analysed);
            ut::expect(fixed.run(fixed_plan) == simulation::Status::analysed);
            expect_same_state(reference, fixed);
        };

        "compact slot keys preserve the seeded trajectory and class populations"_test = [] {
            struct CompactKinetics : TestKinetics
            {
                using SlotKey = std::uint8_t;
            };
            using CompactModel = Model<Elements, CompactKinetics, TestProcesses>;
            using CompactSimulation = kmc::Simulation<CompactModel>;
            static_assert(std::same_as<CompactSimulation::SlotKey, std::uint8_t>);
            static_assert(CompactSimulation::slot_storage_bytes_per_site == 4);
            static_assert(std::same_as<TestSimulation::SlotKey, RateClassKey>);

            auto setup{make_setup()};
            auto geometry{setup.create_geometry()};
            TestSimulation reference{setup, geometry};
            CompactSimulation compact{make_setup<CompactKinetics>(), geometry};
            static_assert(CompactSimulation::site_rate_cache_bytes_per_site == sizeof(Rate));
            expect_same_state(reference, compact);

            simulation::AnalysisPlan<kmc::Simulation<TestModel>> reference_plan;
            reference_plan.add<simulation::limit::Steps>().set_limit(120);
            reference_plan.add<TrackClassCounts>();
            reference_plan.add<simulation::limit::Rejections>().set_limit(4096);
            simulation::AnalysisPlan<kmc::Simulation<CompactModel>> compact_plan;
            compact_plan.template add<simulation::limit::Steps>().set_limit(120);
            compact_plan.template add<TrackClassCounts>();
            compact_plan.template add<simulation::limit::Rejections>().set_limit(4096);

            ut::expect(reference.run(reference_plan) == simulation::Status::analysed);
            ut::expect(compact.run(compact_plan) == simulation::Status::analysed);
            ut::expect(compact.step() == simulation::Step{120});
            expect_same_state(reference, compact);
        };

        "packed storage preserves independent keys and multiword masks"_test = [] {
            struct CompactKinetics : TestKinetics
            {
                using SlotKey = std::uint8_t;
            };
            using CompactModel = Model<Elements, CompactKinetics, TestProcesses>;
            SlotStorage<CompactModel> storage;
            storage.resize(2);
            static_assert(decltype(storage)::bytes_per_site == 4);

            std::vector<KineticClass> classes(21);
            classes[12].rate = 0.3_Hz;
            classes[13].rate = 0.7_Hz;
            classes[19].rate = 0.1_Hz;
            classes[20].rate = 0.2_Hz;

            storage.template get<SiteRule>(0).set(0, 12);
            storage.template get<SiteRule>(1).set(0, 13);
            auto& diffusion{ storage.template get<ClusterRule>(0) };
            for (SlotId slot : { 0u, 7u, 8u, 11u })
                diffusion.set(slot, 19);
            for (SlotId slot{}; slot < ClusterRule::slot_count; ++slot)
            {
                const bool active{ slot == 0 or slot == 7 or slot == 8 or slot == 11 };
                ut::expect(storage.key(0, slot + 1) == (active ? 19u : 0u));
                ut::expect(storage.key(1, slot + 1) == 0u);
            }

            ut::expect(storage.rate(0, classes) == Rate{});
            // Compare against the previous logical scan, including zero rates,
            // word boundaries, unequal rates and upper-endpoint rounding.
            auto compare_selection = [&](auto const& slots) {
                for (double draw : {0., 0.1, 0.3, 0.4, 0.5, 0.6, 0.7, 1.0})
                {
                    Rate residual{draw};
                    const auto expected{rate_tree::select_interval(residual, TestProcesses::slot_count,
                        [&](SlotId slot) { return classes[slots.key(0, slot)].rate; })};
                    const auto selected{slots.select(0, Rate{draw}, classes)};
                    ut::expect(selected.slot == expected);
                    ut::expect(selected.key == slots.key(0, expected));
                }
            };
            compare_selection(storage);

            SlotStorage<Model<Elements, LocationKinetics, TestProcesses>> independent;
            independent.resize(1);
            independent.template get<SiteRule>(0).set(0, 12);
            for (SlotId slot : {0u, 7u, 8u, 11u})
                independent.template get<ClusterRule>(0).set(slot, 19);
            independent.template get<ClusterRule>(0).set(3, 18); // initialized key, zero rate
            compare_selection(independent);

            ut::expect(storage.refresh_rate(0, classes) == classes[12].rate + classes[19].rate * 4u);
            ut::expect(storage.refresh_rate(1, classes) == classes[13].rate);
            ut::expect(storage.rate(0, classes) == classes[12].rate + classes[19].rate * 4u);
            ut::expect(storage.rate(1, classes) == classes[13].rate);

            diffusion.clear(7);
            ut::expect(diffusion.key(7) == 0u);
            ut::expect(diffusion.key(8) == 19u);
            diffusion.clear(0);
            diffusion.clear(8);
            diffusion.clear(11);
            ut::expect(diffusion.rate(classes) == Rate{});
            diffusion.set(1, 20);
            diffusion.set(10, 20);
            for (SlotId slot{}; slot < ClusterRule::slot_count; ++slot)
                ut::expect(storage.key(0, slot + 1) == (slot == 1 or slot == 10 ? 20u : 0u));
            ut::expect(storage.refresh_rate(0, classes) == classes[12].rate + classes[20].rate * 2u);
            ut::expect(storage.rate(0, classes) == classes[12].rate + classes[20].rate * 2u);
            diffusion = {};
            ut::expect(storage.refresh_rate(0, classes) == classes[12].rate);
            ut::expect(storage.rate(0, classes) == classes[12].rate);
            for (SlotId slot{}; slot < ClusterRule::slot_count; ++slot)
                ut::expect(storage.key(0, slot + 1) == 0u);
            ut::expect(storage.key(0, 0) == 12u);
            ut::expect(storage.key(1, 0) == 13u);

            storage.template get<SiteRule>(0) = {};
            storage.cache_rate(0, Rate{});
            ut::expect(storage.rate(0, classes) == Rate{});
            ut::expect(ut::throws<std::logic_error>([&] {
                (void)storage.select(0, Rate{}, classes);
            }));
        };

        "compact slot keys reject out-of-range class keys"_test = [] {
            struct OverflowKinetics : TestKinetics
            {
                using SlotKey = std::uint8_t;
                RateClassKey key(Descriptor const& desc) const
                {
                    return TestKinetics::key(desc) + 256;
                }
            };
            using OverflowModel = Model<Elements, OverflowKinetics, TestProcesses>;
            ut::expect(ut::throws<std::overflow_error>([] {
                kmc::Simulation<OverflowModel> simulation{ make_setup<OverflowKinetics>() };
            }));
        };

        "shared geometry preserves independent state and seeded trajectories"_test = [] {
            auto setup{ make_setup() };
            auto geometry{setup.create_geometry()};
            TestSimulation independent{setup};
            TestSimulation pooled{setup, geometry};
            auto another_setup{setup};
            TestSimulation another{another_setup, geometry};
            geometry.reset();

            ut::expect(&pooled.microstate().geometry() == &another.microstate().geometry());
            ut::expect(&pooled.microstate().geometry() != &independent.microstate().geometry());
            expect_same_state(independent, pooled);
            expect_same_state(independent, another);

            auto run = [&](TestSimulation& simulation) {
                simulation::AnalysisPlan<kmc::Simulation<TestModel>> plan;
                plan.add<simulation::limit::Steps>().set_limit(20);
                plan.add<TrackClassCounts>();
                plan.add<simulation::limit::Rejections>().set_limit(4096);
                ut::expect(simulation.run(plan) == simulation::Status::analysed);
                ut::expect(not plan.get<simulation::limit::Rejections>().stop_requested(simulation));
                ut::expect(simulation.step() == simulation::Step{ 20 });
            };

            run(pooled);
            expect_same_state(independent, another);
            run(independent);
            run(another);
            expect_same_state(independent, pooled);
            expect_same_state(independent, another);
        };

        "topology-only geometry preserves position-independent seeded trajectories"_test = [] {
            auto setup{ make_setup() };
            setup.prepare_geometry(lattice::geometry::Storage::all);
            TestSimulation full{ setup };
            setup.initializer_geometry_storage = lattice::geometry::Storage::none;
            setup.prepare_geometry(lattice::geometry::Storage::none);
            TestSimulation compact{ setup };
            ut::expect(not compact.microstate().geometry().has_positions());
            ut::expect(not compact.microstate().geometry().has_basis_indices());
            expect_same_state(full, compact);

            auto run = [](TestSimulation& simulation) {
                simulation::AnalysisPlan<kmc::Simulation<TestModel>> plan;
                plan.add<simulation::limit::Steps>().set_limit(40);
                plan.add<TrackClassCounts>();
                plan.add<simulation::limit::Rejections>().set_limit(4096);
                ut::expect(simulation.run(plan) == simulation::Status::analysed);
                ut::expect(simulation.step() == simulation::Step{40});
            };
            run(full);
            run(compact);
            expect_same_state(full, compact);
        };

        "split and uninterrupted runs yield exactly the same final state"_test = [] {
            auto setup{ make_setup() };
            TestSimulation uninterrupted{ setup }, resumed{ setup };
            simulation::AnalysisPlan<kmc::Simulation<TestModel>> one_pass;
            one_pass.add<simulation::limit::Steps>().set_limit(40);
            one_pass.add<TrackClassCounts>();
            one_pass.add<simulation::limit::Rejections>().set_limit(4096);
            auto const full_status{ uninterrupted.run(one_pass) };
            ut::expect(not one_pass.get<simulation::limit::Rejections>().stop_requested(uninterrupted));
            ut::expect(full_status == simulation::Status::analysed);
            ut::expect(ut::eq(uninterrupted.step(), simulation::Step{ 40 }));

            simulation::AnalysisPlan<kmc::Simulation<TestModel>> first_phase;
            first_phase.add<simulation::limit::Steps>().set_limit(15);
            first_phase.add<TrackClassCounts>();
            first_phase.add<simulation::limit::Rejections>().set_limit(4096);
            auto const first_status{ resumed.run(first_phase) };
            ut::expect(not first_phase.get<simulation::limit::Rejections>().stop_requested(resumed));
            ut::expect(first_status == simulation::Status::analysed);
            ut::expect(ut::eq(resumed.step(), simulation::Step{ 15 }));

            simulation::AnalysisPlan<kmc::Simulation<TestModel>> second_phase;
            second_phase.add<simulation::limit::Steps>().set_limit(40);
            second_phase.add<TrackClassCounts>();
            second_phase.add<simulation::limit::Rejections>().set_limit(4096);
            auto const second_status{ resumed.run(second_phase) };
            ut::expect(not second_phase.get<simulation::limit::Rejections>().stop_requested(resumed));
            ut::expect(second_status == simulation::Status::analysed);
            ut::expect(ut::eq(resumed.step(), simulation::Step{ 40 }));
            expect_same_state(uninterrupted, resumed);
        };
    };
}

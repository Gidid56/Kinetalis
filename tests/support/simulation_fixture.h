#pragma once
#include "kmc/simulation.h"
#include "kmc/process.h"
#include "kmc/analysis_plan.h"
#include "lattice/lattice.h"
#include "simulation/random_engine.h"
#include "physics/equations/kinetics.h"

#include <algorithm>
#include <array>
#include <bit>
#include <boost/ut.hpp>
#include <cstddef>
#include <ranges>
#include <utility>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace test::simulation_fixture
{
    namespace ut = boost::ut;
    using namespace kmc;
    using namespace physics::unit::literals;
    using chemistry::Element;
    using lattice::Site;
    using lattice::Lattice;
    using lattice::AtomicUnitCell;
    using physics::quantity::Energy;
    using physics::quantity::Length;
    using physics::Ratio;
    using physics::Fraction;

    struct SiteRule
    {
        static constexpr event::Type event{ event::Type::dissolution };
        static constexpr std::size_t slot_count{ 1 };
        static constexpr std::size_t cluster_size{ 1 };
        bool enabled{ true };
        bool allow_gold{ false };
        std::vector<std::size_t>* source_checks{};

        bool is_candidate(Site const& site) const
        {
            if (source_checks and site.index() < source_checks->size())
                ++(*source_checks)[site.index()];

            return enabled and (site.element() == Element::Ag or
                   (allow_gold and site.element() == Element::Au)) and
                   site.coordination() < lattice::max_coordination;
        }

        bool is_rejected(event::Location const& location) const
        {
            return location.source().coordination() > 8;
        }

        void execute(event::Location const& location, lattice::Lattice& lattice) const
        {
            location.source().set_element(lattice, Element::none);
        }


        std::string settings() const { return "test site rule"; }
    };

    struct ClusterRule
    {
        static constexpr event::Type event{ event::Type::diffusion };
        static constexpr std::size_t slot_count{ lattice::max_coordination };
        static constexpr std::size_t cluster_size{ 2 };
        bool enabled{ true };

        bool has_slot(Site const& source, SlotId slot) const
        {
            return slot < source.max_neighbors();
        }

        event::Location location(
            Site& source, SlotId slot, lattice::Lattice& lattice) const
        {
            return event::Location{ &source,
                lattice.neighbor(source.neighbor_index() + static_cast<lattice::Index>(slot)) };
        }

        bool is_candidate(Site const& site) const
        {
            return enabled and site.is_occupied() and
                   site.coordination() < lattice::max_coordination;
        }

        bool is_candidate(event::Location const& location) const
        {
            return location.sites()[1]->is_vacant();
        }

        bool is_rejected(event::Location const& location) const
        {
            return location.sites()[1]->coordination() < 9;
        }

        void execute(event::Location const& location, lattice::Lattice& lattice) const
        {
            const auto element{ location.source().element() };
            location.sites()[1]->set_element(lattice, element);
            location.source().set_element(lattice, Element::none);
        }


        std::string settings() const { return "test cluster rule"; }
    };

    static_assert(kmc::Process<SiteRule>);
    static_assert(kmc::Process<ClusterRule>);

    using TestProcesses = kmc::Processes<SiteRule, ClusterRule>;

    // Test-only static class mapping. Preserve the original fixture's key order
    // and rates, without depending on a production electrochemical model.
    class TestKinetics : public kmc::Kinetics
    {
    public:
        struct Descriptor
        {
            event::Type event{};
            chemistry::Element element{};
            lattice::Coordination coordination{};
            auto operator<=>(Descriptor const&) const = default;
        };

        static constexpr std::size_t invalidation_hops{ 1 };

        static RateClassKey static_key(Descriptor const& desc)
        {
            auto const event_it{ std::ranges::find(events, desc.event) };
            auto const element_it{ std::ranges::find(lattice::active_elements, desc.element) };
            if (event_it == events.end() or element_it == lattice::active_elements.end() or
                desc.coordination >= lattice::max_coordination)
                throw std::out_of_range{ "Invalid test kinetic descriptor." };
            return static_cast<RateClassKey>(1 +
                ((event_it - events.begin()) * lattice::active_elements.size() +
                    (element_it - lattice::active_elements.begin())) *
                lattice::max_coordination + desc.coordination);
        }

        RateClassKey key(Descriptor const& desc) const { return static_key(desc); }

        std::size_t number_keys() const noexcept
        {
            return 1 + events.size() * lattice::active_elements.size() * lattice::max_coordination;
        }

        Descriptor descriptor(RateClassKey key) const
        {
            if (key == 0 or key >= number_keys())
                throw std::out_of_range{ "Invalid test kinetic class key." };
            auto index{ static_cast<std::size_t>(key - 1) };
            auto const coordination{ static_cast<lattice::Coordination>(index % lattice::max_coordination) };
            index /= lattice::max_coordination;
            auto const element{ lattice::active_elements[index % lattice::active_elements.size()] };
            return { events[index / lattice::active_elements.size()], element, coordination };
        }

        Descriptor classify(event::Type type, event::Location const& location, lattice::Lattice const&) const
        {
            return { type, location.source().element(), location.source().coordination() };
        }

        Rate rate(Descriptor const& kinetic_class) const
        {
            const auto base{ kinetic_class.event == event::Type::dissolution ? 0.24_eV : 0.30_eV };
            const auto barrier{ base + 0.005_eV * static_cast<double>(kinetic_class.coordination) };
            return physics::equations::kinetics::tst_rate(Fraction{ 1 }, Energy{ barrier }, temperature());
        }

        void refresh_rates() {}
        std::string settings() const { return "Test kinetics"; }

    private:
        static constexpr std::array events{ event::Type::diffusion, event::Type::dissolution,
            event::Type::deposition };
    };

    using Descriptor = TestKinetics::Descriptor;
    using ModelBase = TestKinetics;

    struct TwoHopKinetics final : TestKinetics
    {
        static constexpr std::size_t invalidation_hops{ 2 };
    };

    using TestModel = kmc::Model<TestKinetics, TestProcesses>;
    using TestSimulation = RejectionTreeSimulation<TestModel>;
    using TwoHopModel = kmc::Model<TwoHopKinetics, TestProcesses>;
    using TwoHopSimulation = RejectionTreeSimulation<TwoHopModel>;

    template <class KineticsT = TestKinetics>
    Setup<kmc::Model<KineticsT, TestProcesses>> make_setup()
    {
        using ModelT = kmc::Model<KineticsT, TestProcesses>;
        Setup<ModelT> setup;
        setup.name = "KMC incremental update integration test";
        setup.seed = simulation::Seed{ 1, 2, 3, 4, 5, 6, 7, 8 };
        setup.model = ModelT{ KineticsT{} };
        setup.make_lattice = [] {
            auto cell{ lattice::AtomicUnitCell::conventional<lattice::Bravais::cF>(400_pm)
                .fill(chemistry::Atom{ Element::Au }) };
            lattice::Lattice lattice{ cell };
            lattice.scale_shape(lattice::Parameters::all(1600_pm));
            using enum math::Axis;
            lattice.set_periodic_boundaries(x | y | z);
            lattice.construct_sites();
            lattice.construct_neighbor_list();
            lattice.set_fill_function([](lattice::Lattice& lattice, simulation::RandomEngine&) {
                for (auto& site : lattice.sites())
                {
                    if (site.index() % 9 == 0)
                        site.set_element(lattice, Element::none);
                    else if (site.index() % 3 == 1)
                        site.set_element(lattice, Element::Ag);
                }
            });
            return lattice;
        };
        return setup;
    }

    template <class SimulationT>
    void expect_reference_state(SimulationT const& simulation, TestProcesses const& processes, Step step)
    {
        auto const& lattice{ simulation.lattice() };
        auto const& classes{ simulation.kinetics().kinetic_classes() };
        constexpr auto block_size{ std::size_t{ 1 } << rate_tree::baseLevel };
        std::vector<Rate> block_sums((lattice.sites().size() + block_size - 1) / block_size);
        std::vector<std::size_t> expected_counts(classes.size());

        auto add = [&](Rate& site_sum, Descriptor const& descriptor) {
            auto const key{ ModelBase::static_key(descriptor) };
            ut::expect(ut::that % key > 0) << "active class has nonzero key, step " << step;
            ut::expect(ut::that % key < classes.size()) << "class key within table, step " << step;
            if (key == 0 or key >= classes.size())
                return;
            auto const* model{ &simulation.model().kinetics() };
            ut::expect(model != nullptr and model->descriptor(key) == descriptor)
                << "model descriptor matches rebuilt class, step " << step;
            ut::expect(classes[key].is_initialized())
                << "kinetic class initialized, step " << step;
            ut::expect(ut::eq(classes[key].rate.value(), simulation.model().kinetics().rate(descriptor).value()))
                << "cached model rate, step " << step;
            ++expected_counts[key];
            site_sum += simulation.model().kinetics().rate(descriptor);
        };

        for (auto const& site : lattice.sites())
        {
            Rate site_sum{};
            const bool site_eligible{ processes.get<SiteRule>().is_candidate(site) };
            const bool cluster_eligible{ processes.get<ClusterRule>().is_candidate(site) };
            const event::Location source{ const_cast<Site*>(&site) };

            // Match the production summation hierarchy: accumulate rates within
            // each process before adding its total to the site's rate. A flat
            // sum of all event rates can differ by a few floating-point ULPs.
            Rate site_process_rate{};
            if (site_eligible and kmc::is_location_candidate(processes.get<SiteRule>(), source))
                add(site_process_rate, Descriptor{ SiteRule::event, source.source().element(),
                    source.source().coordination() });
            site_sum += site_process_rate;

            Rate cluster_process_rate{};
            if (cluster_eligible)
                for (auto const* target : lattice.neighbors(site))
                {
                    const event::Location location{
                        const_cast<Site*>(&site), const_cast<Site*>(target)
                    };
                    if (kmc::is_location_candidate(processes.get<ClusterRule>(), location))
                        add(cluster_process_rate, Descriptor{ ClusterRule::event,
                            location.source().element(), location.source().coordination() });
                }
            site_sum += cluster_process_rate;

            block_sums[site.index() / block_size] += site_sum;
            ut::expect(ut::eq(site.is_source_eligible(), site_eligible or cluster_eligible))
                << "cached source eligibility, step " << step << ", site " << site.index();
            ut::expect(not site.is_site_update_queued())
                << "site-update queue cleared, step " << step << ", site " << site.index();
            ut::expect(not site.is_block_update_queued())
                << "block-update queue cleared, step " << step << ", site " << site.index();
            auto const actual_occupied{ std::ranges::count_if(lattice.neighbors(site),
                [](auto const* other) { return other->is_occupied(); }) };
            ut::expect(ut::eq(static_cast<std::size_t>(site.coordination()),
                static_cast<std::size_t>(actual_occupied)))
                << "coordination after event, step " << step;
        }

        ut::expect(ut::eq(classes.size(), simulation.model().kinetics().number_keys()));
        auto const& counts{ simulation.class_counts() };
        ut::expect(ut::eq(counts.size(), classes.size()));
        for (std::size_t key{}; key < counts.size(); ++key)
            if (simulation.class_counts_enabled())
                ut::expect(ut::eq(counts[key], expected_counts[key]))
                    << "kinetic class count key " << key << ", step " << step;
            else
                ut::expect(ut::eq(counts[key], std::size_t{}))
                    << "disabled class counts remain zero, key " << key;

        auto const& tree{ simulation.rate_tree() };
        for (std::size_t i{}; i < block_sums.size(); ++i)
            ut::expect(ut::eq(tree.block_rate(static_cast<lattice::Index>(i * block_size)).value(),
                block_sums[i].value()))
                << "block rate, block " << i << ", step " << step;

        // Independent full bottom-up reduction using the production tree's
        // summation order, rather than its recursive update implementation.
        std::vector<Rate> level(std::bit_ceil(block_sums.size()));
        std::ranges::copy(block_sums, level.begin());
        for (auto count{ level.size() }; count > 1; count /= 2)
            for (std::size_t i{}; i < count / 2; ++i)
                level[i] = level[2 * i] + level[2 * i + 1];
        ut::expect(ut::eq(tree.rate_sum().value(), level.front().value()))
            << "root rate matches full reconstruction at step " << step;
    }

    template <class SimulationT = TestSimulation>
    class CheckingObserverT final : public Observer
    {
    public:
        explicit CheckingObserverT(Step target, TestProcesses processes = {}, Step initial_step = 0)
            : Observer{ Resolution{ 1, 1.0 } }, target_{ target },
              last_step_{ initial_step }, processes_{ processes }
        { }

        std::string_view name() const override { return "kmc-integration-test"; }
        bool requires_class_counts() const override { return true; }
        bool stop_requested(Simulation const&) const override { return last_step_ >= target_; }

        void observe_started(Simulation const& simulation) override
        {
            expect_reference_state(dynamic_cast<SimulationT const&>(simulation), processes_, simulation.step());
        }

        void observe_selected(event::Record const& record) override
        {
            ++selections_;
            bool rejected{};
            auto const& source{ record.location().source() };
            if (record.sites().size() == 1)
            {
                ++site_selections_;
                ut::expect(processes_.get<SiteRule>().is_candidate(source))
                    << "selected site has valid source";
                ut::expect(kmc::is_location_candidate(processes_.get<SiteRule>(), record.location()))
                    << "selected site is a candidate";
                rejected = kmc::is_rejected(processes_.get<SiteRule>(), record.location());
                ut::expect(record.type == SiteRule::event);
            }
            else
            {
                ++cluster_selections_;
                ut::expect(processes_.get<ClusterRule>().is_candidate(source))
                    << "selected cluster has valid source";
                ut::expect(kmc::is_location_candidate(processes_.get<ClusterRule>(), record.location()))
                    << "selected cluster is a candidate";
                rejected = kmc::is_rejected(processes_.get<ClusterRule>(), record.location());
                ut::expect(record.type == ClusterRule::event);
            }
            auto const expected_key{ ModelBase::static_key(Descriptor{
                record.type, source.element(), source.coordination() }) };
            ut::expect(ut::eq(record.class_key, expected_key))
                << "selected event carries the registered kinetic class";
            ut::expect(ut::eq(record.outcome == event::Outcome::rejected, rejected))
                << "postselection rejection matches rule";
            if (record.outcome == event::Outcome::rejected)
                ++rejections_;
        }

        void observe_processed(event::Record const& record) override
        {
            ut::expect(record.outcome == event::Outcome::accepted);
            ++processed_;
            if (record.sites().size() == 1)
                ++accepted_site_events_;
            else
                ++accepted_cluster_events_;
        }

        void take_snapshot(Simulation const& simulation) override
        {
            if (simulation.step() == last_step_)
                return;
            ut::expect(ut::eq(simulation.step(), last_step_ + 1))
                << "one accepted event per validated snapshot";
            last_step_ = simulation.step();
            expect_reference_state(dynamic_cast<SimulationT const&>(simulation),
                processes_, last_step_);
        }

        Step last_step() const { return last_step_; }
        std::size_t selected_count() const { return selections_; }
        std::size_t rejected_count() const { return rejections_; }
        std::size_t processed_count() const { return processed_; }
        std::size_t site_selections() const { return site_selections_; }
        std::size_t accepted_site_events() const { return accepted_site_events_; }
        std::size_t accepted_cluster_events() const { return accepted_cluster_events_; }
        std::size_t cluster_selections() const { return cluster_selections_; }

    private:
        Step target_{};
        Step last_step_{};
        TestProcesses processes_;
        std::size_t selections_{};
        std::size_t rejections_{};
        std::size_t processed_{};
        std::size_t site_selections_{};
        std::size_t cluster_selections_{};
        std::size_t accepted_site_events_{};
        std::size_t accepted_cluster_events_{};
    };

    using CheckingObserver = CheckingObserverT<>;

    struct StopWithoutStepping final : Observer
    {
        explicit StopWithoutStepping(bool track_counts) : track_counts_{ track_counts } { }

        bool requires_class_counts() const override { return track_counts_; }
        bool stop_requested(Simulation const&) const override { return true; }
        std::string_view name() const override { return "stop-without-stepping"; }

    private:
        bool track_counts_{};
    };

    class FirstAcceptedObserver final : public Observer
    {
    public:
        std::string_view name() const override { return "first-accepted-event"; }
        bool stop_requested(Simulation const&) const override { return accepted_; }

        void observe_processed(event::Record const& record) override
        {
            accepted_ = true;
            source_index_ = record.sites()[0]->index();
        }

        lattice::Index source_index() const { return source_index_; }
        bool accepted() const { return accepted_; }

    private:
        bool accepted_{};
        lattice::Index source_index_{};
    };

    inline void expect_same_state(TestSimulation const& a, TestSimulation const& b)
    {
        ut::expect(ut::eq(a.step(), b.step())) << "step after resume";
        ut::expect(ut::eq(a.time().value(), b.time().value())) << "time after resume";
        ut::expect(a.rng().state() == b.rng().state()) << "RNG state after resume";
        ut::expect(ut::eq(a.rejection_fraction().value(), b.rejection_fraction().value()))
            << "rejection fraction after resume";
        ut::expect(ut::eq(a.rate_tree().rate_sum().value(), b.rate_tree().rate_sum().value()))
            << "total rate after resume";
        ut::expect(a.kinetics().kinetic_classes() == b.kinetics().kinetic_classes())
            << "kinetic class rates after resume";
        ut::expect(a.class_counts() == b.class_counts()) << "class populations after resume";
        for (std::size_t i{}; i < a.lattice().sites().size(); ++i)
        {
            ut::expect(a.lattice().sites()[i].element() ==
                b.lattice().sites()[i].element()) << "occupancy after resume, site " << i;
            ut::expect(ut::eq(a.lattice().sites()[i].coordination(),
                b.lattice().sites()[i].coordination())) << "coordination after resume, site " << i;
        }
    }
}

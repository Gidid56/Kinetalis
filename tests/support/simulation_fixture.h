#pragma once
#include "kmc/simulation.h"
#include "kmc/process.h"
#include "simulation/analysis_plan.h"
#include "microstate/element/elements.h"
#include "simulation/rng.h"
#include "physics/equations/kinetics.h"

#include <algorithm>
#include <array>
#include <bit>
#include <boost/ut.hpp>
#include <cstddef>
#include <optional>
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
    using Elements = microstate::Elements<>;
    using Site = Elements::Site;
    using Coordination = microstate::element::Count;
    inline constexpr std::array elements{ Element::Ag, Element::Au };
    inline constexpr std::size_t max_coordination{ 12 };
    enum class Category { none, diffusion, dissolution, deposition };
    using physics::quantity::Energy;
    using physics::quantity::Length;
    using physics::Ratio;
    using physics::Fraction;

    struct SiteRule
    {
        static constexpr auto geometry_storage{lattice::geometry::Storage::none};
        static constexpr std::string_view name{ "site_rule" };
        static constexpr Category category{ Category::dissolution };
        static constexpr std::size_t slot_count{ 1 };
        static constexpr std::size_t invalidation_hops{ 1 };
        bool enabled{ true };
        bool allow_gold{ false };
        std::vector<std::size_t>* source_checks{};

        event::Location location(Site const& source, SlotId, Elements const&) const
        {
            return event::Location{ source.index() };
        }

        bool is_candidate(Site const& site) const
        {
            if (source_checks and site.index() < source_checks->size())
                ++(*source_checks)[site.index()];

            return enabled and (site.element() == Element::Ag or
                   (allow_gold and site.element() == Element::Au)) and
                   site.coordination() < max_coordination;
        }

        bool is_rejected(event::Location const& location, Elements const& crystal) const
        {
            return crystal.coordination(location.source()) > 8;
        }

        void execute(event::Location const& location, Elements& lattice) const
        {
            lattice.set_element(location.source(), Element::none);
        }


        std::string settings() const { return "test site rule"; }
    };

    struct ClusterRule
    {
        static constexpr auto geometry_storage{lattice::geometry::Storage::none};
        static constexpr std::string_view name{ "cluster_rule" };
        static constexpr Category category{ Category::diffusion };
        static constexpr std::size_t slot_count{ max_coordination };
        static constexpr std::size_t invalidation_hops{ 1 };
        bool enabled{ true };
        Coordination min_target_coordination{ 9 };

        bool has_slot(Site const& source, SlotId slot) const
        {
            return slot < source.max_neighbors();
        }

        event::Location location(
            Site const& source, SlotId slot, Elements const& lattice) const
        {
            return event::Location{ source.index(), lattice.geometry().neighbors(source.index())[slot] };
        }

        bool is_candidate(Site const& site) const
        {
            return enabled and site.is_occupied() and
                   site.coordination() < max_coordination;
        }

        bool is_candidate(event::Location const& location, Elements const& crystal) const
        {
            return crystal.site(location.sites()[1]).is_vacant();
        }

        bool is_rejected(event::Location const& location, Elements const& crystal) const
        {
            return crystal.coordination(location.sites()[1]) < min_target_coordination;
        }

        void execute(event::Location const& location, Elements& lattice) const
        {
            lattice.exchange(location.source(), location.sites()[1]);
        }


        std::string settings() const { return "test cluster rule"; }
    };

    static_assert(kmc::IsProcess<SiteRule, Elements>);
    static_assert(kmc::IsProcess<ClusterRule, Elements>);

    using TestProcesses = kmc::Processes<SiteRule, ClusterRule>;

    // Test-only static class mapping. Preserve the original fixture's key order
    // and rates, without depending on a production electrochemical model.
    class TestKinetics : public kmc::Kinetics
    {
    public:
        static constexpr auto geometry_storage{lattice::geometry::Storage::none};
        struct Descriptor
        {
            Category event{};
            chemistry::Element element{};
            Coordination coordination{};
            auto operator<=>(Descriptor const&) const = default;
        };

        static constexpr std::size_t invalidation_hops{ 1 };
        static constexpr auto classification{ Classification::source };

        static RateClassKey static_key(Descriptor const& desc)
        {
            auto const event_it{ std::ranges::find(events, desc.event) };
            auto const element_it{ std::ranges::find(elements, desc.element) };
            if (event_it == events.end() or element_it == elements.end() or
                desc.coordination >= max_coordination)
                throw std::out_of_range{ "Invalid test kinetic descriptor." };
            return static_cast<RateClassKey>(1 +
                ((event_it - events.begin()) * elements.size() +
                    (element_it - elements.begin())) *
                max_coordination + desc.coordination);
        }

        RateClassKey key(Descriptor const& desc) const { return static_key(desc); }

        std::size_t number_keys() const noexcept
        {
            return 1 + events.size() * elements.size() * max_coordination;
        }

        Descriptor descriptor(RateClassKey key) const
        {
            if (key == 0 or key >= number_keys())
                throw std::out_of_range{ "Invalid test kinetic class key." };
            auto index{ static_cast<std::size_t>(key - 1) };
            auto const coordination{ static_cast<Coordination>(index % max_coordination) };
            index /= max_coordination;
            auto const element{ elements[index % elements.size()] };
            return { events[index / elements.size()], element, coordination };
        }

        Descriptor classify(auto const& process, Elements::Site const& source) const
        {
            return { process.category, source.element(), source.coordination() };
        }

        Rate rate(Descriptor const& kinetic_class) const
        {
            const auto base{ kinetic_class.event == Category::dissolution ? 0.24_eV : 0.30_eV };
            const auto barrier{ base + 0.005_eV * static_cast<double>(kinetic_class.coordination) };
            return physics::equations::kinetics::tst_rate(Fraction{ 1 }, Energy{ barrier }, temperature());
        }

        void refresh_rates() {}
        std::string settings() const { return "Test kinetics"; }

    private:
        static constexpr std::array events{ Category::diffusion, Category::dissolution,
            Category::deposition };
    };

    using Descriptor = TestKinetics::Descriptor;
    using ModelBase = TestKinetics;

    struct TwoHopKinetics final : TestKinetics
    {
        static constexpr std::size_t invalidation_hops{ 2 };
    };

    using TestModel = kmc::Model<Elements, TestKinetics, TestProcesses>;
    using TestSimulation = kmc::Simulation<TestModel>;
    using TwoHopModel = kmc::Model<Elements, TwoHopKinetics, TestProcesses>;
    using TwoHopSimulation = kmc::Simulation<TwoHopModel>;

    template <class Kinetics_>
    struct UncachedModel : kmc::Model<Elements, Kinetics_, TestProcesses>
    {
        using Base = kmc::Model<Elements, Kinetics_, TestProcesses>;
        using Base::Base;
        static constexpr bool cache_site_rates{ false };
    };

    template <class Kinetics_ = TestKinetics,
        class Model_ = kmc::Model<Elements, Kinetics_, TestProcesses>>
    simulation::Setup<Model_> make_setup()
    {
        simulation::Setup<Model_> setup;
        setup.name = "KMC incremental update integration test";
        setup.seed = simulation::Seed{ 1, 2, 3, 4, 5, 6, 7, 8 };
        setup.model = Model_{ Kinetics_{} };
        setup.geometry.emplace(lattice::Specification{ .unit_cell = lattice::UnitCell::conventional<lattice::Bravais::cF>(400_pm),
              .scale = lattice::Parameters::all(1600_pm),
              .periodic_boundaries = math::Axis::x | math::Axis::y | math::Axis::z });
        setup.initialize = [](lattice::SharedGeometry geometry, simulation::RNG&) {
            Elements crystal{ std::move(geometry) };
            crystal.fill(Element::Au);
            for (auto site : crystal.sites())
            {
                if (site.index() % 9 == 0)
                    crystal.set_element(site.index(), Element::none);
                else if (site.index() % 3 == 1)
                    crystal.set_element(site.index(), Element::Ag);
            }
            return crystal;
        };
        return setup;
    }

    template <class Simulation_>
    void expect_reference_state(Simulation_ const& simulation, TestProcesses const& processes, simulation::Step step)
    {
        auto const& lattice{ simulation.microstate() };
        auto const& classes{ simulation.kinetics().kinetic_classes() };
        constexpr auto block_size{ std::size_t{ 1 } << rate_tree::base_level };
        std::vector<Rate> block_sums((lattice.sites().size() + block_size - 1) / block_size);
        std::vector<std::size_t> expected_counts(classes.size());

        auto add = [&](Descriptor const& descriptor) -> Rate {
            auto const key{ ModelBase::static_key(descriptor) };
            ut::expect(ut::that % key > 0) << "active class has nonzero key, step " << step;
            ut::expect(ut::that % key < classes.size()) << "class key within table, step " << step;
            if (key == 0 or key >= classes.size())
                return {};
            auto const* model{ &simulation.model().kinetics() };
            ut::expect(model != nullptr and model->descriptor(key) == descriptor)
                << "model descriptor matches rebuilt class, step " << step;
            ut::expect(classes[key].is_initialized())
                << "kinetic class initialized, step " << step;
            ut::expect(ut::eq(classes[key].rate.value(), simulation.model().kinetics().rate(descriptor).value()))
                << "cached model rate, step " << step;
            ++expected_counts[key];
            return simulation.model().kinetics().rate(descriptor);
        };

        for (auto const& site : lattice.sites())
        {
            Rate site_sum{};
            const bool site_eligible{ processes.get<SiteRule>().is_candidate(site) };
            const bool cluster_eligible{ processes.get<ClusterRule>().is_candidate(site) };
            const event::Location source{ site.index() };

            // Reconstruct from the physical predicates, not the cached slots.
            // Source-classified diffusion uses one class rate times its multiplicity.
            Rate site_process_rate{};
            if (site_eligible and kmc::is_location_candidate(processes.get<SiteRule>(), source, lattice))
                site_process_rate = add(Descriptor{ SiteRule::category, site.element(),
                    site.coordination() });
            site_sum += site_process_rate;

            Rate cluster_process_rate{};
            Rate cluster_class_rate{};
            std::size_t cluster_count{};
            if (cluster_eligible)
                for (auto target : lattice.neighbors(site))
                {
                    const event::Location location{
                        site.index(), target.index()
                    };
                    if (kmc::is_location_candidate(processes.get<ClusterRule>(), location, lattice))
                    {
                        cluster_class_rate = add(Descriptor{ ClusterRule::category,
                            site.element(), site.coordination() });
                        ++cluster_count;
                        cluster_process_rate += cluster_class_rate;
                    }
                }
            if constexpr (Simulation_::Model::Kinetics::classification == Classification::source)
                cluster_process_rate = cluster_class_rate * cluster_count;
            site_sum += cluster_process_rate;

            block_sums[site.index() / block_size] += site_sum;
            ut::expect(ut::eq(simulation.source_eligible(site.index()), site_eligible or cluster_eligible))
                << "cached source eligibility, step " << step << ", site " << site.index();
            ut::expect(not simulation.site_update_queued(site.index()))
                << "site-update queue cleared, step " << step << ", site " << site.index();
            ut::expect(not simulation.block_update_queued(site.index()))
                << "block-update queue cleared, step " << step << ", site " << site.index();
            auto const actual_occupied{ std::ranges::count_if(lattice.neighbors(site),
                [](auto other) { return other.is_occupied(); }) };
            ut::expect(ut::eq(static_cast<std::size_t>(site.coordination()),
                static_cast<std::size_t>(actual_occupied)))
                << "coordination after event, step " << step;
        }

        ut::expect(ut::eq(classes.size(), simulation.model().kinetics().number_keys()));
        auto const& counts{ simulation.class_counts() };
        ut::expect(ut::eq(counts.size(), classes.size()));
        for (std::size_t key{}; key < counts.size(); ++key)
            if (simulation.class_counts_enabled(classes[key].process))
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

    template <class Simulation_ = TestSimulation>
    class CheckingObserverT final : public simulation::Observer<Simulation_>, public EventObserver
    {
    public:
        explicit CheckingObserverT(simulation::Step target, TestProcesses processes = {}, simulation::Step initial_step = 0)
            : target_{ target }, last_step_{ initial_step }, processes_{ processes }
        { this->set_resolution({1, 1.0}); }

        std::string_view name() const override { return "kmc-integration-test"; }
        bool requires_class_counts(kmc::ProcessId) const override { return true; }
        bool observes_stopping() const override { return true; }
        bool stop_requested(Simulation_ const&) const override { return last_step_ >= target_; }

        void initialize(Simulation_ const& simulation) override
        {
            crystal_ = &simulation.microstate();
            expect_reference_state(simulation, processes_, simulation.step());
        }

        bool observes_selected() const override { return true; }
        void observe_selected(event::Record const& record) override
        {
            ++selections_;
            bool rejected{};
            auto const source{ crystal_->site(record.location().source()) };
            if (record.sites().size() == 1)
            {
                ++site_selections_;
                ut::expect(processes_.get<SiteRule>().is_candidate(source))
                    << "selected site has valid source";
                ut::expect(kmc::is_location_candidate(processes_.get<SiteRule>(), record.location(), *crystal_))
                    << "selected site is a candidate";
                rejected = kmc::is_rejected(processes_.get<SiteRule>(), record.location(), *crystal_);
                ut::expect(record.process == ProcessId{1});
            }
            else
            {
                ++cluster_selections_;
                ut::expect(processes_.get<ClusterRule>().is_candidate(source))
                    << "selected cluster has valid source";
                ut::expect(kmc::is_location_candidate(processes_.get<ClusterRule>(), record.location(), *crystal_))
                    << "selected cluster is a candidate";
                rejected = kmc::is_rejected(processes_.get<ClusterRule>(), record.location(), *crystal_);
                ut::expect(record.process == ProcessId{2});
            }
            auto const expected_key{ ModelBase::static_key(Descriptor{
                record.process == 1 ? SiteRule::category : ClusterRule::category, source.element(), source.coordination() }) };
            ut::expect(ut::eq(record.class_key, expected_key))
                << "selected event carries the registered kinetic class";
            ut::expect(ut::eq(record.outcome == event::Outcome::rejected, rejected))
                << "postselection rejection matches rule";
            if (record.outcome == event::Outcome::rejected)
                ++rejections_;
        }

        bool observes_processed() const override { return true; }
        void observe_processed(event::Record const& record) override
        {
            ut::expect(record.outcome == event::Outcome::accepted);
            ++processed_;
            if (record.sites().size() == 1)
                ++accepted_site_events_;
            else
                ++accepted_cluster_events_;
        }

        void snapshot(Simulation_ const& simulation) override
        {
            if (simulation.step() == last_step_)
                return;
            ut::expect(ut::eq(simulation.step(), last_step_ + 1))
                << "one accepted event per validated snapshot";
            last_step_ = simulation.step();
            expect_reference_state(simulation,
                processes_, last_step_);
        }

        simulation::Step last_step() const { return last_step_; }
        std::size_t selected_count() const { return selections_; }
        std::size_t rejected_count() const { return rejections_; }
        std::size_t processed_count() const { return processed_; }
        std::size_t site_selections() const { return site_selections_; }
        std::size_t accepted_site_events() const { return accepted_site_events_; }
        std::size_t accepted_cluster_events() const { return accepted_cluster_events_; }
        std::size_t cluster_selections() const { return cluster_selections_; }

    private:
        Elements const* crystal_{};
        simulation::Step target_{};
        simulation::Step last_step_{};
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

    template <class Simulation_>
    struct TrackClassCounts final : kmc::Observer<Simulation_>
    {
        bool requires_class_counts(kmc::ProcessId) const override { return true; }
        bool observes_snapshots() const override { return false; }
        std::string_view name() const override { return "track-class-counts"; }
    };

    template <class Simulation_>
    struct StopWithoutStepping final : kmc::Observer<Simulation_>
    {
        explicit StopWithoutStepping(bool track_counts, kmc::ProcessId process = {})
            : track_counts_{track_counts}, process_{process} {}

        bool requires_class_counts(kmc::ProcessId id) const override
        {
            return track_counts_ and (process_ == kmc::ProcessId{} or process_ == id);
        }
        bool observes_stopping() const override { return true; }
        bool stop_requested(Simulation_ const&) const override { return true; }
        std::string_view name() const override { return "stop-without-stepping"; }

    private:
        bool track_counts_{};
        kmc::ProcessId process_{};
    };

    template <class Simulation_>
    class FirstAcceptedObserver final : public kmc::Observer<Simulation_>
    {
    public:
        std::string_view name() const override { return "first-accepted-event"; }
        bool observes_stopping() const override { return true; }
        bool stop_requested(Simulation_ const&) const override { return accepted(); }

        bool observes_processed() const override { return true; }
        void observe_processed(event::Record const& record) override
        {
            location_ = record.location();
        }

        lattice::Index source_index() const { return location_->source(); }
        event::Location const& location() const { return *location_; }
        bool accepted() const { return location_.has_value(); }

    private:
        std::optional<event::Location> location_;
    };

    template <class Simulation_>
    std::vector<RateClassKey> logical_slot_keys(Simulation_ const& simulation)
    {
        std::vector<RateClassKey> keys;
        for (auto const& site : simulation.microstate().sites())
            for (SlotId slot{}; slot < Simulation_::Model::slots_per_site; ++slot)
                keys.push_back(simulation.slot_class_key(site.index(), slot));
        return keys;
    }

    template <class FirstSimulation_, class SecondSimulation_>
    void expect_same_state(FirstSimulation_ const& a, SecondSimulation_ const& b)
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
        ut::expect(logical_slot_keys(a) == logical_slot_keys(b)) << "slot keys after resume";
        for (std::size_t i{}; i < a.microstate().sites().size(); ++i)
        {
            ut::expect(a.microstate().site(static_cast<lattice::Index>(i)).element() ==
                b.microstate().site(static_cast<lattice::Index>(i)).element()) << "occupancy after resume, site " << i;
            ut::expect(ut::eq(a.microstate().site(static_cast<lattice::Index>(i)).coordination(),
                b.microstate().site(static_cast<lattice::Index>(i)).coordination())) << "coordination after resume, site " << i;
        }
    }
}

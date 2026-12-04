#include "kmc/simulation.h"
#include "batch/runner.h"
#include "kmc/process.h"
#include "dealloying/kinetics/linear_bond_breaking.h"
#include "dealloying/kinetics/composition_dependent.h"
#include "output/diagnostics.h"
#include "output/composition.h"
#include "dealloying/analysis/regime.h"
#include "dealloying/analysis/pore_extent.h"
#include "physics/equations/kinetics.h"
#include "kmc/analysis_plan.h"
#include "lattice/lattice.h"
#include "output/kinetic_activity.h"
#include "output/kinetic_statistics.h"
#include "output/site_population.h"
#include "dealloying/analysis/descriptor_format.h"
#include "output/event_flux.h"
#include "output/surface.h"
#include "utility/csv.h"
#include "utility/file.h"

#include <algorithm>
#include <array>
#include <bit>
#include <boost/ut.hpp>
#include <cmath>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <limits>
#include <memory>
#include <numeric>
#include <ranges>
#include <string>
#include <string_view>
#include <vector>

namespace ut = boost::ut;
using namespace boost::ut::literals;
using namespace physics::unit::literals;

namespace
{
    using namespace kmc;
    using chemistry::Element;
    using lattice::Site;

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

    using Processes = kmc::Processes<SiteRule, ClusterRule>;

    using Descriptor = studies::dealloying::kinetics::LinearBondBreaking::Descriptor;
    using ModelBase = studies::dealloying::kinetics::LinearBondBreaking;

    class TestKinetics : public ModelBase
    {
    public:
        static constexpr std::size_t invalidation_hops{ 1 };

        Rate rate(Descriptor const& kinetic_class) const
        {
            const auto base{ kinetic_class.event == event::Type::dissolution ? 0.24_eV : 0.30_eV };
            const auto barrier{ base + 0.005_eV * static_cast<double>(kinetic_class.coordination) };
            return physics::equations::kinetics::tst_rate(Ratio{ 1 }, barrier, temperature());
        }
    };

    struct TwoHopKinetics final : TestKinetics
    {
        static constexpr std::size_t invalidation_hops{ 2 };
    };

    using TestModel = kmc::Model<TestKinetics, Processes>;
    using TestSimulation = RejectionTreeSimulation<TestModel>;
    using TwoHopModel = kmc::Model<TwoHopKinetics, Processes>;
    using TwoHopSimulation = RejectionTreeSimulation<TwoHopModel>;

    template <class KineticsT = TestKinetics>
    Setup<kmc::Model<KineticsT, Processes>> make_setup()
    {
        using ModelT = kmc::Model<KineticsT, Processes>;
        Setup<ModelT> setup;
        setup.name = "KMC incremental update integration test";
        setup.seed = simulation::Seed{ 1, 2, 3, 4, 5, 6, 7, 8 };
        setup.model = ModelT{ KineticsT{} };
        setup.make_lattice = [] {
            auto cell{ lattice::UnitCell::conventional<lattice::Bravais::cF>(400_pm)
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
    void expect_reference_state(SimulationT const& simulation, Processes const& processes, Step step)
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

        auto const& tree{ *simulation.rate_tree() };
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
        explicit CheckingObserverT(Step target, Processes processes = {}, Step initial_step = 0)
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
        Processes processes_;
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

    void expect_same_state(TestSimulation const& a, TestSimulation const& b)
    {
        ut::expect(ut::eq(a.step(), b.step())) << "step after resume";
        ut::expect(ut::eq(a.time().value(), b.time().value())) << "time after resume";
        ut::expect(a.rng().state() == b.rng().state()) << "RNG state after resume";
        ut::expect(ut::eq(a.rejection_fraction(), b.rejection_fraction()))
            << "rejection fraction after resume";
        ut::expect(ut::eq(a.rate_tree()->rate_sum().value(), b.rate_tree()->rate_sum().value()))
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

    ut::suite<"kmc.simulation"> simulation_tests = [] {
        "terminal rejection does not duplicate a step snapshot"_test = [] {
            struct StopAfterRejection final : Observer
            {
                bool rejected{};
                std::string_view name() const override { return "stop-after-rejection"; }
                void observe_selected(event::Record const& record) override
                {
                    rejected = record.outcome == event::Outcome::rejected;
                }
                bool stop_requested(Simulation const& simulation) const override
                {
                    return rejected or simulation.step() >= 120;
                }
            };
            struct Probe final : output::Writer
            {
                std::vector<Observer::Snapshot> snapshots;
                std::optional<Observer::Snapshot> terminal;
                std::string_view name() const override { return "snapshot-probe"; }
                void capture_snapshot(Simulation const& simulation) override
                {
                    snapshots.push_back({ simulation.step(), simulation.time() });
                }
                void capture_final(Simulation const& simulation) override
                {
                    terminal = Observer::Snapshot{ simulation.step(), simulation.time() };
                }
            };

            TestSimulation simulation{ make_setup() };
            AnalysisPlan plan;
            auto& probe{ plan.add<Probe>().set_resolution({ 1, 1.0 }) };
            auto& stop{ plan.add<StopAfterRejection>() };
            ut::expect(simulation.run(plan) == simulation::Status::analysed);
            ut::expect(stop.rejected);
            ut::expect(probe.terminal.has_value() and not probe.snapshots.empty());
            if (not probe.terminal or probe.snapshots.empty())
                return;
            ut::expect(probe.snapshots.size() == simulation.step() + 1);
            ut::expect(probe.snapshots.back().step == simulation.step());
            ut::expect(probe.snapshots.back().time < simulation.time());
            ut::expect(probe.terminal->step == simulation.step());
            ut::expect(probe.terminal->time == simulation.time());
            for (std::size_t i{}; i < probe.snapshots.size(); ++i)
                ut::expect(probe.snapshots[i].step == i);
        };

        "batch skips postprocessing when a sample fails"_test = [] {
            struct FailingObserver final : Observer
            {
                std::string_view name() const override { return "failing-observer"; }
                void observe_started(Simulation const&) override
                {
                    throw std::runtime_error{ "deliberate sample failure" };
                }
            };
            auto const root{ utility::file::create_unique_directory(
                std::filesystem::temp_directory_path(), "kinetalis_batch_failure_test") };
            struct Cleanup
            {
                std::filesystem::path path;
                ~Cleanup()
                {
                    std::error_code ec;
                    std::filesystem::remove_all(path, ec);
                }
            } cleanup{ root };

            for (bool fail : { true, false })
            {
                bool postprocessed{};
                batch::Runner<TestModel> runner{ root, 1 };
                auto const success{ runner.run([&] {
                    batch::Campaign<TestModel> campaign;
                    campaign.name = fail ? "failure" : "success";
                    campaign.replicate_count = 1;
                    campaign.setups.push_back(make_setup());
                    campaign.analysis_plan = [fail](std::filesystem::path const& path) {
                        AnalysisPlan plan;
                        if (fail and path.filename() == "0")
                        {
                            utility::file::write<utility::file::Type::txt>(path / "partial", "partial data");
                            plan.add<FailingObserver>();
                        }
                        else
                            plan.add<StopWithoutStepping>(false);
                        return plan;
                    };
                    campaign.postprocessor = [&](std::filesystem::path const&) { postprocessed = true; };
                    return campaign;
                }) };
                ut::expect(success == not fail);
                ut::expect(postprocessed == not fail);
                if (fail)
                    ut::expect(std::filesystem::exists(root / "failure" / "setups" / "0" / "partial.txt"));
            }
        };

        "pore extent measures directional support and permanently invalidates at a periodic face"_test = [] {
            using studies::dealloying::analysis::PoreExtent;
            auto setup{ make_setup() };
            auto const generator{ setup.make_lattice };
            setup.make_lattice = [generator] {
                auto lattice{ generator() };
                lattice.set_fill_function([](lattice::Lattice& lattice, simulation::RandomEngine&) {
                    lattice.center_site().set_element(lattice, Element::none);
                });
                return lattice;
            };

            TestSimulation simulation{ setup };
            auto& lattice{ simulation.mutable_lattice() };
            auto& seed{ lattice.center_site() };
            auto const origin{ seed.position() };
            PoreExtent extent;
            // Invoke the writer capture interface without stepping the simulation.
            // The manually modified lattice is never used for KMC event selection.
            output::Writer& writer{ extent };
            writer.capture_init(simulation);
            writer.capture_snapshot(simulation);
            ut::expect(extent.last_data().valid);
            for (auto const& radius : extent.last_data().radii)
                ut::expect(radius.value() == 0.0);

            auto const half_cell{ (200_pm).value() };
            auto const neighbor{ std::ranges::find_if(lattice.sites(), [&](auto const& site) {
                auto const delta{ site.position() - origin };
                return std::abs(delta[0].value() - half_cell) < half_cell * 1e-8 and
                       std::abs(delta[1].value() - half_cell) < half_cell * 1e-8 and
                       std::abs(delta[2].value()) < half_cell * 1e-8;
            }) };
            ut::expect(neighbor != lattice.sites().end());
            if (neighbor == lattice.sites().end())
                return;
            neighbor->set_element(lattice, Element::none);
            writer.capture_snapshot(simulation);
            ut::expect(extent.last_data().valid);
            for (std::size_t i{}; i < PoreExtent::directions.size(); ++i)
            {
                auto const& direction{ PoreExtent::directions[i] };
                auto const expected{ direction[0] == 1 and direction[1] == 1
                    ? 2 * half_cell / std::sqrt(3.0) : 0.0 };
                ut::expect(std::abs(extent.last_data().radii[i].value() - expected)
                    < half_cell * 1e-8);
            }

            auto const edge{ std::ranges::max_element(lattice.sites(), {}, [](auto const& site) {
                return site.position()[0].value();
            }) };
            edge->set_element(lattice, Element::none);
            writer.capture_snapshot(simulation);
            ut::expect(not extent.last_data().valid);
            edge->set_element(lattice, Element::Au);
            writer.capture_snapshot(simulation);
            ut::expect(not extent.last_data().valid);

            // Multiple vacancies, no vacancy, and nonperiodic boxes are unsupported.
            ut::expect(ut::throws<std::invalid_argument>([&] { writer.capture_init(simulation); }));
            neighbor->set_element(lattice, Element::Au);
            seed.set_element(lattice, Element::Au);
            ut::expect(ut::throws<std::invalid_argument>([&] { writer.capture_init(simulation); }));
            seed.set_element(lattice, Element::none);
            lattice.set_periodic_boundaries(math::Axis::none);
            ut::expect(ut::throws<std::invalid_argument>([&] { writer.capture_init(simulation); }));
        };

        "stopping predicates use the supplied simulation without retaining a pointer"_test = [] {
            auto setup{ make_setup() };
            TestSimulation first{ setup };
            TestSimulation second{ setup };

            AnalysisPlan plan;
            plan.add<control::StepLimit>(1);

            ut::expect(not plan.stop_requested(first));
            ut::expect(not plan.stop_requested(second));

            ut::expect(first.run(plan) == simulation::Status::analysed);
            ut::expect(ut::eq(first.step(), Step{ 1 }));
            ut::expect(plan.stop_requested(first));
            ut::expect(not plan.stop_requested(second));
        };

        "kinetic-class initialization is independent of its rate"_test = [] {
            KineticClass uninitialized{};
            ut::expect(not uninitialized.is_initialized());

            KineticClass initialized{ .rate = Rate{}, .type = event::Type::diffusion };
            ut::expect(initialized.is_initialized());
            ut::expect(initialized.rate == Rate{});

        };

        "kinetics owns lazy class registration and rate refresh"_test = [] {
            Kinetics kinetics;
            kinetics.resize_classes(4);
            ut::expect(ut::eq(kinetics.kinetic_classes().size(), std::size_t{ 4 }));

            std::size_t evaluations{};
            auto calculate = [&] {
                ++evaluations;
                return Rate{ 3_Hz };
            };
            ut::expect(ut::eq(kinetics.register_class(2, event::Type::dissolution, calculate),
                RateClassKey{ 2 }));
            ut::expect(ut::eq(kinetics.register_class(2, event::Type::dissolution, calculate),
                RateClassKey{ 2 }));
            ut::expect(ut::eq(evaluations, std::size_t{ 1 }));
            ut::expect(kinetics.kinetic_classes()[2].is_initialized());
            ut::expect(kinetics.kinetic_classes()[2].rate == 3_Hz);
            ut::expect(kinetics.kinetic_classes()[2].type == event::Type::dissolution);
            ut::expect(not kinetics.kinetic_classes()[1].is_initialized());

            kinetics.refresh_classes([](RateClassKey key) {
                return Rate{ static_cast<double>(key) * 4_Hz };
            });
            ut::expect(kinetics.kinetic_classes()[2].rate == 8_Hz);
            ut::expect(not kinetics.kinetic_classes()[1].is_initialized());
            ut::expect(ut::throws<std::logic_error>([&] {
                kinetics.register_class(0, event::Type::diffusion, calculate);
            }));
        };

        "kinetic registration and refresh reject invalid rates"_test = [] {
            Kinetics kinetics;
            for (auto invalid : { Rate{ -1.0 },
                                 Rate{ std::numeric_limits<double>::infinity() },
                                 Rate{ std::numeric_limits<double>::quiet_NaN() } })
            {
                ut::expect(ut::throws<std::domain_error>([&] {
                    kinetics.register_class(1, event::Type::diffusion, [=] { return invalid; });
                }));
                ut::expect(not kinetics.kinetic_classes()[1].is_initialized());
            }

            kinetics.register_class(1, event::Type::diffusion, [] { return Rate{}; });
            ut::expect(kinetics.kinetic_classes()[1].is_initialized());

            for (auto invalid : { Rate{ -1.0 },
                                 Rate{ std::numeric_limits<double>::infinity() },
                                 Rate{ std::numeric_limits<double>::quiet_NaN() } })
            {
                ut::expect(ut::throws<std::domain_error>([&] {
                    kinetics.refresh_classes([=](RateClassKey) { return invalid; });
                }));
                ut::expect(kinetics.kinetic_classes()[1].rate == Rate{});
            }

            kinetics.refresh_classes([](RateClassKey) { return Rate{ 2_Hz }; });
            ut::expect(kinetics.kinetic_classes()[1].rate == 2_Hz);
        };

        "event records own their site-pointer storage"_test = [] {
            auto setup{ make_setup() };
            TestSimulation simulation{ setup };
            auto& lattice{ simulation.mutable_lattice() };
            auto& first{ lattice.sites().at(0) };
            auto& second{ lattice.sites().at(1) };

            event::Record site_record{ event::Location{ &first }, SiteRule::event, false, 65537 };
            ut::expect(ut::eq(site_record.sites().size(), std::size_t{ 1 }));
            ut::expect(site_record.sites()[0] == &first);
            ut::expect(site_record.type == SiteRule::event);
            ut::expect(ut::eq(site_record.class_key, RateClassKey{ 65537 }));

            auto site_copy{ site_record };
            ut::expect(site_copy.sites().data() != site_record.sites().data())
                << "a record copy owns its own pointer storage";
            ut::expect(ut::eq(site_copy.sites().size(), std::size_t{ 1 }));
            ut::expect(site_copy.sites()[0] == &first);
            ut::expect(ut::eq(site_copy.class_key, site_record.class_key));

            std::array<Site*, 2> const cluster{ &first, &second };
            event::Record cluster_record{ event::Location{ cluster[0], cluster[1] }, ClusterRule::event, false, 65538 };
            ut::expect(ut::eq(cluster_record.sites().size(), std::size_t{ 2 }));
            ut::expect(cluster_record.sites()[0] == &first);
            ut::expect(cluster_record.sites()[1] == &second);
            ut::expect(cluster_record.type == ClusterRule::event);
            ut::expect(ut::eq(cluster_record.class_key, RateClassKey{ 65538 }));
            ut::expect(std::ranges::equal(cluster_record.sites(), cluster));

            auto cluster_copy{ cluster_record };
            ut::expect(cluster_copy.sites().data() != cluster_record.sites().data())
                << "a cluster record copy owns its own pointer storage";
            ut::expect(std::ranges::equal(cluster_copy.sites(), cluster));
            ut::expect(ut::eq(cluster_copy.class_key, cluster_record.class_key));

            auto cluster_move{ std::move(cluster_copy) };
            ut::expect(ut::eq(cluster_move.sites().size(), std::size_t{ 2 }));
            ut::expect(cluster_move.sites().data() != cluster_record.sites().data());
            ut::expect(cluster_move.sites()[0] == &first);
            ut::expect(cluster_move.sites()[1] == &second);
            ut::expect(ut::eq(cluster_move.class_key, cluster_record.class_key));
        };

        "site and cluster processes execute lattice changes"_test = [] {
            auto setup{ make_setup() };
            TestSimulation simulation{ setup };
            auto& lattice{ simulation.mutable_lattice() };
            SiteRule site_rule;
            ClusterRule cluster_rule;

            auto source_it{ std::ranges::find_if(lattice.sites(), [&](Site const& site) {
                return site_rule.is_candidate(site);
            }) };
            ut::expect(source_it != lattice.sites().end()) << "site candidate exists";
            if (source_it == lattice.sites().end())
                return;

            auto const atoms_before{ lattice.number_atoms() };
            site_rule.execute(event::Location{ &*source_it }, lattice);
            ut::expect(source_it->is_vacant()) << "site rule removes selected atom";
            ut::expect(ut::eq(lattice.number_atoms(), atoms_before - 1));

            Site* source{};
            Site* destination{};
            for (auto& site : lattice.sites())
            {
                for (auto* neighbor : lattice.neighbors(site))
                {
                    std::array<Site*, 2> candidate{ &site, neighbor };
                    if (cluster_rule.is_candidate(site) and
                        kmc::is_location_candidate(cluster_rule, event::Location{ candidate[0], candidate[1] }))
                    {
                        source = &site;
                        destination = neighbor;
                        break;
                    }
                }
                if (source)
                    break;
            }

            ut::expect(source != nullptr) << "cluster candidate exists";
            if (not source)
                return;

            auto const element{ source->element() };
            auto const atoms_before_move{ lattice.number_atoms() };
            std::array<Site*, 2> cluster{ source, destination };
            cluster_rule.execute(event::Location{ cluster[0], cluster[1] }, lattice);
            ut::expect(source->is_vacant()) << "source becomes vacant";
            ut::expect(destination->element() == element) << "destination receives atom";
            ut::expect(ut::eq(lattice.number_atoms(), atoms_before_move))
                << "cluster execution conserves atom count";
        };

        "two-hop invalidation recalculates exactly two neighbor shells"_test = [] {
            std::vector<std::size_t> source_checks;
            auto setup{ make_setup<TwoHopKinetics>() };
            setup.model.processes().get<ClusterRule>().enabled = false;
            setup.model.processes().get<SiteRule>().source_checks = &source_checks;

            TwoHopSimulation simulation{ setup };
            auto const& lattice{ simulation.lattice() };
            source_checks.resize(lattice.sites().size());
            ut::expect(not simulation.model().processes().get<ClusterRule>().enabled)
                << "disabled diffusion remains disabled in copied model";
            static_assert(TwoHopKinetics::invalidation_hops == 2);

            AnalysisPlan plan;
            auto& observer{ plan.add<FirstAcceptedObserver>() };
            auto const status{ simulation.run(plan) };

            ut::expect(status == simulation::Status::analysed);
            ut::expect(observer.accepted());
            if (not observer.accepted())
                return;
            ut::expect(ut::eq(simulation.step(), Step{ 1 }));
            std::vector<bool> expected(lattice.sites().size());
            auto& source{ lattice.sites().at(observer.source_index()) };
            expected[source.index()] = true;
            for (auto* first : lattice.neighbors(source))
            {
                expected[first->index()] = true;
                for (auto* second : lattice.neighbors(*first))
                    expected[second->index()] = true;
            }

            auto beyond_first_shell{ false };
            for (std::size_t index{}; index < expected.size(); ++index)
            {
                const bool visited{ source_checks[index] != 0 };
                ut::expect(ut::eq(visited, expected[index]))
                    << "two-hop visit at source " << index;
                ut::expect(not lattice.sites()[index].is_site_update_queued())
                    << "site-update queue flag cleared after second pass at source " << index;

                if (expected[index] and index != source.index())
                {
                    const auto is_first_neighbor{ std::ranges::any_of(
                        lattice.neighbors(source),
                        [index](auto* site) { return site->index() == index; }) };
                    beyond_first_shell |= not is_first_neighbor;
                }
            }
            ut::expect(beyond_first_shell) << "second shell contains additional sites";
            expect_reference_state(simulation, setup.model.processes(), simulation.step());
        };

        "two-hop incremental updates match full reconstruction"_test = [] {
            auto setup{ make_setup<TwoHopKinetics>() };
            TwoHopSimulation simulation{ setup };
            AnalysisPlan plan;
            auto& checker{ plan.add<CheckingObserverT<TwoHopSimulation>>(
                40, setup.model.processes()) };
            const auto status{ simulation.run(plan) };
            ut::expect(status == simulation::Status::analysed);
            ut::expect(ut::eq(simulation.step(), Step{ 40 }));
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

        "kinetic activity includes the full static class range before any event"_test = [] {
            auto setup{ make_setup() };
            setup.model.processes().get<SiteRule>().enabled = false;
            setup.model.processes().get<ClusterRule>().enabled = false;
            TestSimulation simulation{ setup };

            auto const root{ std::filesystem::temp_directory_path() /
                std::format("kinetalis-static-activity-{}",
                    std::chrono::steady_clock::now().time_since_epoch().count()) };
            struct Cleanup
            {
                std::filesystem::path path;
                ~Cleanup() { std::error_code error; std::filesystem::remove_all(path, error); }
            } cleanup{ root };

            AnalysisPlan plan;
            plan.add<output::KineticActivity<TestModel>>(root);
            ut::expect(simulation.run(plan) == simulation::Status::exhausted);

            auto const activity{ utility::csv::Table{}.read(root / "kinetic_activity/activity") };
            auto const weighted{ utility::csv::Table{}.read(
                root / "kinetic_activity/time_weighted_activity") };
            auto const count{ simulation.model().kinetics().number_keys() };
            ut::expect(ut::eq(activity.front().size(), count + 1));
            ut::expect(ut::eq(weighted.front().size(), count + 1));
            for (std::size_t key{ 1 }; key < count; ++key)
            {
                auto const descriptor{ simulation.model().kinetics().descriptor(
                    static_cast<RateClassKey>(key)) };
                auto const label{ output::DescriptorFormat<Descriptor>::label(descriptor) };
                ut::expect(activity.front()[key + 1] == label);
                ut::expect(weighted.front()[key + 1] == label);
                ut::expect(not simulation.kinetics().kinetic_classes()[key].is_initialized());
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
            Descriptor const silver{ event::Type::dissolution, Element::Ag, 5 };
            Descriptor const gold{ event::Type::dissolution, Element::Au, 5 };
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
            auto make_lattice{ setup.make_lattice };
            setup.make_lattice = [make_lattice] {
                auto lattice{ make_lattice() };
                lattice.set_fill_function([](lattice::Lattice& lattice, simulation::RandomEngine&) {
                    auto& vacancy{ lattice.sites().at(0) };
                    auto* silver{ *lattice.neighbors(vacancy).begin() };
                    vacancy.set_element(lattice, Element::none);
                    silver->set_element(lattice, Element::Ag);
                });
                return lattice;
            };

            TestSimulation simulation{ setup };
            auto const silver{ ModelBase::static_key(Descriptor{
                event::Type::dissolution, Element::Ag, 11 }) };
            auto const gold{ ModelBase::static_key(Descriptor{
                event::Type::dissolution, Element::Au, 11 }) };
            ut::expect(silver != gold);
            ut::expect(simulation.kinetics().kinetic_classes()[silver].is_initialized());
            ut::expect(simulation.kinetics().kinetic_classes()[gold].is_initialized());
        };

        "kinetic statistics request only the necessary observer services"_test = [] {
            using Statistics = output::KineticStatistics<TestModel>;
            using Outcome = event::Outcome;
            using Subscription = Observer::Subscription;

            AnalysisPlan accepted;
            auto const& a{ accepted.add<Statistics>().set_outcomes({ Outcome::accepted }) };
            ut::expect(not accepted.requires_class_counts());
            ut::expect(Observer::has_subscription(
                static_cast<Observer const&>(a).subscriptions(), Subscription::selected));

            AnalysisPlan active;
            auto const& b{ active.add<Statistics>().set_outcomes({ Outcome::active }) };
            ut::expect(active.requires_class_counts());
            ut::expect(not Observer::has_subscription(
                static_cast<Observer const&>(b).subscriptions(), Subscription::selected));

            AnalysisPlan all;
            auto const& c{ all.add<Statistics>() };
            ut::expect(all.requires_class_counts());
            ut::expect(Observer::has_subscription(
                static_cast<Observer const&>(c).subscriptions(), Subscription::selected));
        };

        "legacy output observers write consistent predefined CSV columns"_test = [] {
            auto setup{ make_setup() };
            TestSimulation simulation{ setup };
            const auto root{ std::filesystem::temp_directory_path() /
                std::format("kinetalis-csv-test-{}",
                    std::chrono::steady_clock::now().time_since_epoch().count()) };

            struct Cleanup
            {
                std::filesystem::path path;
                ~Cleanup() { std::error_code error; std::filesystem::remove_all(path, error); }
            } cleanup{ root };

            AnalysisPlan plan;
            plan.add<output::Composition>(root)
                .set_resolution({ .min_snapshot_step = 1, .snapshot_scale_factor = 1.0 });
            plan.add<output::Time>(root)
                .set_resolution({ .min_snapshot_step = 1, .snapshot_scale_factor = 1.0 });
            plan.add<output::KineticActivity<TestModel>>(root)
                .set_resolution({ .min_snapshot_step = 1, .snapshot_scale_factor = 1.0 });
            using Statistics = output::KineticStatistics<TestModel>;
            auto& statistics{ plan.add<Statistics>(root)
                .set_outcomes({ event::Outcome::active, event::Outcome::accepted })
                .set_resolution({ .min_snapshot_step = 1, .snapshot_scale_factor = 1.0 }) };
            auto& site_population{ plan.add<output::SitePopulation>(root)
                .set_resolution({ .min_snapshot_step = 1, .snapshot_scale_factor = 1.0 }) };
            plan.add<output::EventFlux>(root)
                .set_resolution({ .min_snapshot_step = 1, .snapshot_scale_factor = 1.0 });
            plan.add<CheckingObserver>(32, setup.model.processes());

            ut::expect(simulation.run(plan) == simulation::Status::analysed);
            ut::expect(not statistics.counts().at(event::Outcome::accepted).empty())
                << "descriptor-based statistics record accepted kinetic events";
            ut::expect(not statistics.counts().at(event::Outcome::active).empty());
            ut::expect(statistics.counts().at(event::Outcome::rejected).empty());
            auto const statistics_root{ root / "kinetic_statistics" };
            ut::expect(std::filesystem::exists(statistics_root / "accepted" / "000000 step_0.csv"));
            ut::expect(std::filesystem::exists(statistics_root / "active" / "000000 step_0.csv"));
            ut::expect(not std::filesystem::exists(statistics_root / "rejected"));
            ut::expect(not std::filesystem::exists(statistics_root / "transitions"));

            std::map<output::SitePopulation::SiteKey, std::size_t> expected_sites;
            for (auto const& site : simulation.lattice().sites())
                if (site.is_occupied() and site.is_surface())
                    ++expected_sites[{ site.element(), site.coordination() }];
            for (auto const& [site, count] : expected_sites)
                ut::expect(ut::eq(site_population.counts().at(site), count))
                    << "physical site population matches complete lattice scan";
            for (auto const& [site, count] : site_population.counts())
                ut::expect(ut::eq(count, expected_sites[site]))
                    << "incremental site population contains no spurious sites";

            auto read_csv = [&](std::string const& filename, std::size_t expected_columns) {
                auto path{ root / filename };
                path += ".csv";
                std::ifstream stream{ path };
                ut::expect(stream.is_open()) << filename << " exists";
                std::vector<std::string> lines;
                for (std::string line; std::getline(stream, line);)
                {
                    ut::expect(ut::eq(static_cast<std::size_t>(
                        std::ranges::count(line, ',')) + 1, expected_columns))
                        << filename << " has a fixed number of CSV columns";
                    lines.push_back(std::move(line));
                }
                ut::expect(ut::that % lines.size() > 2) << filename << " has snapshot rows";
                return lines;
            };

            auto const site_columns{ lattice::active_elements.size() * lattice::max_coordination + 2 };
            for (auto const* file : {
                "site_population/site_count",
                "site_population/population",
                "site_population/time_weighted_site_count",
                "site_population/time_weighted_population"
            })
                read_csv(file, site_columns);

            auto const& classes{ simulation.kinetics().kinetic_classes() };
            auto lines{ read_csv("kinetic_activity/activity", classes.size() + 1) };
            read_csv("kinetic_activity/time_weighted_activity", classes.size() + 1);

            auto const activity_table{ utility::csv::Table{}.read(root / "kinetic_activity/activity") };
            auto const weighted_table{ utility::csv::Table{}.read(
                root / "kinetic_activity/time_weighted_activity") };
            ut::expect(activity_table.rows_match_header());
            ut::expect(weighted_table.rows_match_header());
            for (std::size_t key{ 1 }; key < classes.size(); ++key)
            {
                auto const label{ output::DescriptorFormat<Descriptor>::label(
                    simulation.model().kinetics().descriptor(static_cast<RateClassKey>(key))) };
                ut::expect(activity_table.front()[key + 1] == label)
                    << "class key has a stable label, including uninitialized classes " << key;
                ut::expect(weighted_table.front()[key + 1] == label)
                    << "weighted activity uses the same fixed class order";

                if (classes[key].is_initialized())
                    continue;

                for (std::size_t row{ 1 }; row < activity_table.size(); ++row)
                {
                    ut::expect(activity_table[row][key + 1] == "0")
                        << "unencountered classes have zero activity";
                    ut::expect(weighted_table[row][key + 1] == "0")
                        << "unencountered classes have zero weighted activity";
                }
            }

            // Three declared event types plus step and time, two fields per type.
            auto const flux_columns{ std::size_t{ 2 } +
                2 * (enum_values<event::Type>().size() - 1) };
            read_csv("event_flux", flux_columns);

            auto composition_path{ root / "composition.csv" };
            ut::expect(std::filesystem::exists(composition_path));
            auto const composition{ utility::csv::Table{}.read(composition_path) };
            ut::expect(composition.rows_match_header());
            ut::expect(ut::eq(composition.size(), std::size_t{ 34 }));
            utility::csv::Table::Row expected_composition_header{ "key:step", "time/s" };
            for (auto element : lattice::active_elements)
                expected_composition_header.push_back(std::format("{}_fraction", element));
            ut::expect(composition.front() == expected_composition_header)
                << "composition header uses the configured element order";

            auto const site_data{ utility::csv::Table{}.read(root / "site_population/site_count") };
            ut::expect(site_data.rows_match_header());
            utility::csv::Table::Row expected_site_header{ "key:step", "time/s" };
            for (auto element : lattice::active_elements)
                for (lattice::Coordination coordination{}; coordination < lattice::max_coordination;
                    ++coordination)
                    expected_site_header.push_back(std::format("{}_{}",
                        enum_name(element), static_cast<unsigned>(coordination)));
            ut::expect(site_data.front() == expected_site_header)
                << "surface populations retain every predefined element/coordination class";

            read_csv("time", 2);

            for (auto const& name : {
                "composition", "time",
                "kinetic_activity/activity", "kinetic_activity/time_weighted_activity",
                "site_population/site_count", "site_population/population",
                "site_population/time_weighted_site_count",
                "site_population/time_weighted_population", "event_flux"
            })
            {
                auto data{ root / name };
                data += ".data.csv";
                auto schema{ root / name };
                schema += ".schema.csv";
                ut::expect(not std::filesystem::exists(data))
                    << "finalized writer removed temporary data " << name;
                ut::expect(not std::filesystem::exists(schema))
                    << "finalized writer removed temporary schema " << name;
            }
        };

        "site populations are independent of composition-dependent kinetic classes"_test = [] {
            auto base_setup{ make_setup() };
            using CompositionModel = kmc::Model<
                studies::dealloying::kinetics::CompositionDependent, Processes>;
            Setup<CompositionModel> setup;
            setup.name = base_setup.name;
            setup.seed = base_setup.seed;
            setup.make_lattice = base_setup.make_lattice;
            RejectionTreeSimulation<CompositionModel> simulation{ setup };
            AnalysisPlan plan;
            auto& site_population{ plan.add<output::SitePopulation>() };
            plan.add<control::StepLimit>(25);

            ut::expect(simulation.run(plan) == simulation::Status::analysed);
            std::map<output::SitePopulation::SiteKey, std::size_t> expected_sites;
            for (auto const& site : simulation.lattice().sites())
                if (site.is_occupied() and site.is_surface())
                    ++expected_sites[{ site.element(), site.coordination() }];

            for (auto const& [site, count] : expected_sites)
                ut::expect(ut::eq(site_population.counts().at(site), count))
                    << "composition-dependent classes do not change physical populations";
            for (auto const& [site, count] : site_population.counts())
                ut::expect(ut::eq(count, expected_sites[site]))
                    << "all physical classes match direct enumeration";
        };

        "no active events exhausts without selecting an event"_test = [] {
            auto setup{ make_setup() };
            setup.model.processes().get<SiteRule>().enabled = false;
            setup.model.processes().get<ClusterRule>().enabled = false;
            TestSimulation simulation{ setup };
            expect_reference_state(simulation, setup.model.processes(), 0);
            ut::expect(ut::eq(simulation.rate_tree()->rate_sum().value(), 0.0));
            AnalysisPlan plan;
            ut::expect(simulation.run(plan) == simulation::Status::exhausted);
            ut::expect(ut::eq(simulation.step(), Step{}));
            ut::expect(ut::eq(simulation.rejection_fraction(), 0.0));
        };

        "regime surface tracks events even without passivation detection"_test = [] {
            using Regime = studies::dealloying::analysis::Regime;
            auto setup{ make_setup() };
            TestSimulation simulation{ setup };

            const auto root{ std::filesystem::temp_directory_path() /
                std::format("kinetalis-regime-surface-{}",
                    std::chrono::steady_clock::now().time_since_epoch().count()) };
            struct Cleanup
            {
                std::filesystem::path path;
                ~Cleanup() { std::error_code error; std::filesystem::remove_all(path, error); }
            } cleanup{ root };

            AnalysisPlan plan;
            auto& regime{ plan.add<Regime>(root / "regime") };
            auto& reference{ plan.add<output::Surface>(root / "reference") };
            plan.add<control::StepLimit>(40);

            ut::expect(not plan.requires_class_counts());
            ut::expect(simulation.run(plan) == simulation::Status::analysed);
            ut::expect(ut::eq(regime.surface().sites(), reference.sites()));
            ut::expect(ut::eq(regime.surface().bonds(), reference.bonds()));
            ut::expect(ut::eq(regime.surface().sites(), simulation.lattice().surface_atoms()));
            ut::expect(ut::eq(regime.surface().bonds(), simulation.lattice().broken_bonds()));
        };

        "regime arrest detection enables kinetic-class counts on demand"_test = [] {
            using Regime = studies::dealloying::analysis::Regime;

            AnalysisPlan plain;
            auto& plain_regime{ plain.add<Regime>() };
            ut::expect(not plain.requires_class_counts());
            plain_regime.set_marker_conditions(Regime::Condition::porous);
            ut::expect(not plain.requires_class_counts());

            AnalysisPlan marker_only;
            marker_only.add<Regime>().set_marker_conditions(Regime::Condition::arrested);
            ut::expect(marker_only.requires_class_counts());

            AnalysisPlan stopping;
            auto& regime{ stopping.add<Regime>() };
            regime.set_stop_conditions(Regime::Condition::arrested)
                .set_threshold(Regime::Condition::arrested, 0.0);
            stopping.add<control::StepLimit>(5);
            ut::expect(stopping.requires_class_counts());

            auto setup{ make_setup() };
            TestSimulation simulation{ setup };
            ut::expect(not simulation.class_counts_enabled());
            ut::expect(simulation.run(stopping) == simulation::Status::analysed);
            ut::expect(simulation.class_counts_enabled());
            expect_reference_state(simulation, setup.model.processes(), simulation.step());
        };

        "class populations are enabled on demand and rebuilt when resuming"_test = [] {
            auto setup{ make_setup() };
            TestSimulation simulation{ setup };

            ut::expect(not simulation.class_counts_enabled());
            for (auto const count : simulation.class_counts())
                ut::expect(ut::eq(count, std::size_t{}));

            AnalysisPlan plain;
            plain.add<control::StepLimit>(15);
            ut::expect(simulation.run(plain) == simulation::Status::analysed);
            ut::expect(ut::eq(simulation.step(), Step{ 15 }));
            ut::expect(not simulation.class_counts_enabled());
            for (auto const count : simulation.class_counts())
                ut::expect(ut::eq(count, std::size_t{}));

            auto const keys_before{ simulation.slot_class_keys() };
            auto const rate_before{ simulation.rate_tree()->rate_sum() };

            AnalysisPlan counting;
            counting.add<StopWithoutStepping>(true);
            ut::expect(counting.requires_class_counts());
            ut::expect(simulation.run(counting) == simulation::Status::analysed);
            ut::expect(simulation.class_counts_enabled());
            expect_reference_state(simulation, setup.model.processes(), simulation.step());
            ut::expect(simulation.slot_class_keys() == keys_before);
            ut::expect(simulation.rate_tree()->rate_sum() == rate_before);

            AnalysisPlan no_counting;
            no_counting.add<StopWithoutStepping>(false);
            ut::expect(not no_counting.requires_class_counts());
            ut::expect(simulation.run(no_counting) == simulation::Status::analysed);
            ut::expect(not simulation.class_counts_enabled());
            for (auto const count : simulation.class_counts())
                ut::expect(ut::eq(count, std::size_t{}));
            ut::expect(simulation.slot_class_keys() == keys_before);
            ut::expect(simulation.rate_tree()->rate_sum() == rate_before);

            AnalysisPlan counting_again;
            counting_again.add<StopWithoutStepping>(true);
            ut::expect(simulation.run(counting_again) == simulation::Status::analysed);
            expect_reference_state(simulation, setup.model.processes(), simulation.step());
        };

        "initial static kinetic-class tables and block rates match a full reconstruction"_test = [] {
            auto setup{ make_setup() };
            TestSimulation simulation{ setup };
            expect_reference_state(simulation, setup.model.processes(), 0);
            ut::expect(ut::that % simulation.rate_tree()->rate_sum().value() > 0.0)
                << "simulation has selectable events";
        };

        "reconstruction matches every accepted event and validates rejected selections"_test = [] {
            auto setup{ make_setup() };
            TestSimulation simulation{ setup };
            AnalysisPlan plan;
            auto& checker{ plan.add<CheckingObserver>(120, setup.model.processes()) };
            auto const status{ simulation.run(plan) };
            ut::expect(status == simulation::Status::analysed) << "stopped at target step";
            ut::expect(ut::eq(simulation.step(), Step{ 120 }));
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

        "observer dispatch respects subscriptions and independent snapshot deadlines"_test = [] {
            struct Probe final : Observer
            {
                explicit Probe(bool active, Resolution resolution)
                    : Observer{ resolution }, active_{ active } { }

                std::string_view name() const override { return "dispatch-probe"; }
            private:
                Subscription subscriptions() const override
                {
                    return active_ ? Subscription::all : Subscription::none;
                }

            public:
                // If the disabled observer is polled, it would terminate the run.
                bool stop_requested(Simulation const&) const override { return not active_; }
                void observe_selected(event::Record const&) override { ++selected_; }
                void observe_processed(event::Record const&) override { ++processed_; }
                void observe_started(Simulation const&) override { ++started_; }
                void observe_completed(Simulation const&) override { ++completed_; }
                void take_snapshot(Simulation const& simulation) override
                {
                    snapshots_.push_back(simulation.step());
                }

                bool active_{};
                std::size_t selected_{}, processed_{}, started_{}, completed_{};
                std::vector<Step> snapshots_;
            };

            TestSimulation simulation{ make_setup() };
            AnalysisPlan plan;
            auto& disabled{ plan.add<Probe>(true, Observer::Resolution{ 1, 1.0 }) };
            auto& fast{ plan.add<Probe>(false, Observer::Resolution{ 2, 1.0 }) };
            auto& slow{ plan.add<Probe>(true, Observer::Resolution{ 3, 1.0 }) };
            // Settings changed after registration must be reflected at run entry.
            disabled.active_ = false;
            fast.active_ = true;
            plan.add<control::StepLimit>(5);

            ut::expect(simulation.run(plan) == simulation::Status::analysed);
            ut::expect(ut::eq(simulation.step(), Step{ 5 }));
            ut::expect(ut::eq(disabled.started_, std::size_t{ 1 }));
            ut::expect(ut::eq(disabled.completed_, std::size_t{ 1 }));
            ut::expect(ut::eq(disabled.selected_, std::size_t{}));
            ut::expect(ut::eq(disabled.processed_, std::size_t{}));
            ut::expect(disabled.snapshots_.empty());
            ut::expect(ut::eq(fast.processed_, std::size_t{ 5 }));
            ut::expect(ut::eq(slow.processed_, std::size_t{ 5 }));
            ut::expect(ut::that % fast.selected_ >= fast.processed_);
            ut::expect(ut::eq(slow.selected_, fast.selected_));
            ut::expect(fast.snapshots_ == std::vector<Step>{ 0, 2, 4 } or
                       fast.snapshots_ == std::vector<Step>{ 1, 2, 4 });
            ut::expect(slow.snapshots_ == std::vector<Step>{ 0, 3 } or
                       slow.snapshots_ == std::vector<Step>{ 1, 3 });
        };

        "split and uninterrupted runs yield exactly the same final state"_test = [] {
            auto setup{ make_setup() };
            TestSimulation uninterrupted{ setup }, resumed{ setup };
            AnalysisPlan one_pass;
            auto& full_check{ one_pass.add<CheckingObserver>(160, setup.model.processes()) };
            auto const full_status{ uninterrupted.run(one_pass) };
            ut::expect(full_status == simulation::Status::analysed);
            ut::expect(ut::eq(full_check.last_step(), Step{ 160 }));

            AnalysisPlan first_phase;
            auto& first_check{ first_phase.add<CheckingObserver>(50, setup.model.processes()) };
            auto const first_status{ resumed.run(first_phase) };
            ut::expect(first_status == simulation::Status::analysed);
            ut::expect(ut::eq(first_check.last_step(), Step{ 50 }));

            AnalysisPlan second_phase;
            auto& second_check{ second_phase.add<CheckingObserver>(160, setup.model.processes(), Step{ 50 }) };
            auto const second_status{ resumed.run(second_phase) };
            ut::expect(second_status == simulation::Status::analysed);
            ut::expect(ut::eq(second_check.last_step(), Step{ 160 }));
            ut::expect(ut::eq(second_check.processed_count(), std::size_t{ 110 }));
            expect_same_state(uninterrupted, resumed);
        };
    };
}

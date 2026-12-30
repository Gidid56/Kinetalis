#include "dealloying/setups/setups.h"
#include "kmc/simulation.h"
#include "simulation/analysis_plan.h"
#include "simulation/limits.h"
#include "dealloying/analysis/regime.h"
#include "dealloying/analysis/event_flux.h"
#include "utility/csv.h"
#include "physics/equations/geometry.h"
#include "kmc/observers/surface.h"
#include <boost/ut.hpp>
#include <chrono>
#include <cmath>
#include <stop_token>
#include <filesystem>
#include <format>

namespace ut = boost::ut;
using namespace boost::ut::literals;
using namespace physics::unit::literals;

namespace
{
    using namespace kmc;
    namespace dealloying = study::dealloying;
    using Model = dealloying::Model;
    using TestSimulation = kmc::Simulation<Model>;

    auto make_setup()
    {
        auto setup{ dealloying::setup::internal_cavity(0.25, 1.1_V, 300_K, 4_nm) };
        setup.seed = simulation::Seed{ 1, 2, 3, 4, 5, 6, 7, 8 };
        return setup;
    }

    using Condition = study::dealloying::analysis::Regime::Condition;
    static_assert(magic_enum::enum_contains(Condition::none));
    static_assert(enums::array<Condition, int>{}.size() == 6);

    ut::suite<"dealloying.regime"> tests = [] {
        "named zero regime condition remains indexable"_test = [] {
            enums::array<Condition, int> conditions{};
            conditions[Condition::none] = 1;
            ut::expect(conditions.at(Condition::none) == 1);
            ut::expect(std::format("{}", Condition::none) == "none");
        };

        "passivation uses the realized initial site fraction including vacancies"_test = [] {
            using Regime = study::dealloying::analysis::Regime;
            using enum chemistry::Element;
            auto setup{ make_setup() };
            setup.initializer_geometry_storage = lattice::geometry::Storage::positions;
            setup.initialize = [](lattice::SharedGeometry geometry, simulation::RNG&) {
                Model::Microstate crystal{ std::move(geometry) };
                crystal.fill(Ag);
                for (auto site : crystal.sites())
                    if (site.index() % 2 == 0)
                        crystal.set_element(site.index(), Au);
                crystal.set_element(crystal.center_site().index(), none);
                return crystal;
            };
            TestSimulation simulation{ setup };
            auto const& crystal{ simulation.microstate() };
            const auto occupied{ crystal.number_atoms() };
            const auto sites{ crystal.size() };
            const auto surface{ crystal.surface_atoms() };
            const auto x0{ crystal.fraction(Au).value() };
            const auto occupied_fraction{ x0 * sites / occupied };
            const auto inventory{ static_cast<double>(sites - occupied) / surface };
            const auto expected{ x0 / (1 - x0) * inventory };
            const auto normalized{ occupied_fraction / (1 - occupied_fraction) * inventory };
            ut::expect(normalized > expected);

            simulation::AnalysisPlan<kmc::Simulation<Model>> plan;
            auto& regime{ plan.add<Regime>() };
            regime.set_marker_conditions(Condition::passivated)
                .set_threshold(Condition::passivated, (expected + normalized) / 2);
            plan.add<simulation::limit::Steps>().set_limit(0);
            ut::expect(simulation.run(plan) == simulation::Status::analysed);
            ut::expect(not regime.has_reached(Condition::passivated));
            ut::expect(simulation.step() == simulation::Step{0});

            TestSimulation reference{ setup };
            simulation::AnalysisPlan<kmc::Simulation<Model>> reference_plan;
            auto& reference_regime{ reference_plan.add<Regime>() };
            reference_regime.set_marker_conditions(Condition::passivated)
                .set_threshold(Condition::passivated, expected * 0.99);
            reference_plan.add<simulation::limit::Steps>().set_limit(0);
            ut::expect(reference.run(reference_plan) == simulation::Status::analysed);
            ut::expect(reference_regime.has_reached(Condition::passivated));
        };

        "standalone regime agrees with phase, surface and flux observers"_test = [] {
            using Regime = dealloying::analysis::Regime;
            using Phases = dealloying::analysis::Phases;
            using EventFlux = dealloying::analysis::EventFlux;
            using enum Phases::Phase;
            for (auto periodic : {math::Axis::none, math::Axis::x | math::Axis::y | math::Axis::z})
                for (bool passivation : {false, true})
                {
                    auto setup{make_setup()};
                    setup.geometry->periodic_boundaries = periodic;
                    TestSimulation sim{setup}, minimal{setup}, selective{setup};
                    TestSimulation::AnalysisPlan plan, reference_plan, selective_plan;
                    auto& phases{plan.add<Phases>().set({7, 1.0})};
                    auto& surface{plan.add<kmc::observer::Surface>().set({7, 1.0})};
                    auto& flux{plan.add<EventFlux>().set({7, 1.0})};
                    auto& regime{plan.add<Regime>().set({7, 1.0})};
                    auto configure = [passivation](Regime& observer) {
                        observer.set_marker_conditions(Condition::arrested | Condition::porous | Condition::bifurcated)
                            .set_threshold(Condition::arrested, 0.5)
                            .set_threshold(Condition::porous, 0.99)
                            .set_threshold(Condition::bifurcated, 1.0);
                        if (passivation)
                            observer.set_marker_conditions(Condition::passivated)
                                .set_threshold(Condition::passivated, 0.005);
                    };
                    configure(regime);
                    auto& selective_regime{selective_plan.add<Regime>().set({7, 1.0})};
                    configure(selective_regime);
                    selective_plan.add<simulation::limit::Steps>().set_limit(40);
                    selective_plan.add<simulation::limit::Rejections>().set_limit(4096);
                    plan.add<simulation::limit::Steps>().set_limit(40);
                    plan.add<simulation::limit::Rejections>().set_limit(4096);
                    reference_plan.add<simulation::limit::Steps>().set_limit(40);
                    reference_plan.add<simulation::limit::Rejections>().set_limit(4096);

                    const auto x0{sim.microstate().fraction(chemistry::Element::Au).value()};
                    double maximum_excess{std::numeric_limits<double>::lowest()};
                    enums::array<Condition, std::optional<Phases::Data>> expected{};
                    auto same_data = [](Phases::Data const& actual, Phases::Data const& reference) {
                        ut::expect(actual.step == reference.step);
                        ut::expect(actual.time == reference.time);
                        for (auto phase : Phases::active_phases)
                        {
                            ut::expect(actual.fractions[phase] == reference.fractions[phase]);
                            ut::expect(actual.correlation_lengths[phase] == reference.correlation_lengths[phase]);
                        }
                    };
                    std::stop_source stop;
                    plan.set_snapshot_consumer([&](auto const& observer, TestSimulation const& simulation) {
                        if (&observer != &regime) return;
                        ut::expect(regime.pore_sites() == phases.count(pore));
                        ut::expect(regime.pristine_sites() == phases.count(pristine));
                        ut::expect(regime.pore_length() == phases.correlation_length(pore));
                        ut::expect(regime.solid_length() == phases.correlation_length(solid));
                        ut::expect(regime.phases().last_data().step == simulation.step());
                        ut::expect(regime.phases().last_data().correlation_lengths[pore] == regime.pore_length());
                        ut::expect(regime.phases().last_data().correlation_lengths[solid] == regime.solid_length());
                        ut::expect(regime.broken_bonds() == surface.bonds());
                        ut::expect(regime.surface_sites().has_value() == passivation);
                        if (passivation)
                            ut::expect(regime.surface_sites().value_or(0) == surface.sites());

                        const auto& dissolution{flux.last_data()[dealloying::Event::dissolution]};
                        ut::expect(regime.dissolution_flux() == dissolution.value);
                        ut::expect(regime.maximum_dissolution_flux() == dissolution.maximum);
                        const auto relative{flux.relative_flux(dealloying::Event::dissolution)};
                        ut::expect(regime.relative_dissolution_flux() == relative);

                        const auto volume{simulation.microstate().geometry().shape().volume() * phases.fraction(pore)};
                        const auto ratio{physics::equation::sphere::radius(volume) / phases.correlation_length(pore)};
                        const auto excess{ratio * 4. / 3. - 1.0};
                        if (excess > maximum_excess) maximum_excess = excess.value();
                        ut::expect(regime.maximum_surface_excess() == maximum_excess);

                        auto mark = [&](Condition condition, bool reached) {
                            if (reached and not expected[condition]) expected[condition] = phases.last_data();
                            auto const& actual{regime.snapshots()[condition]};
                            ut::expect(actual.has_value() == expected[condition].has_value());
                            if (actual and expected[condition]) same_data(*actual, *expected[condition]);
                        };
                        mark(Condition::porous, phases.fraction(pristine) < 0.99);
                        mark(Condition::bifurcated, ratio > 1.0);
                        mark(Condition::arrested, relative and *relative < 0.5);
                        mark(Condition::passivated, passivation and x0 < 1.0 and surface.sites() != 0 and
                            x0 / (1.0 - x0) * static_cast<double>(phases.count(pore)) /
                                static_cast<double>(surface.sites()) >= 0.005);
                        if (simulation.step() == 14) stop.request_stop();
                    });
                    ut::expect(sim.run(plan, stop.get_token()) == simulation::Status::paused);
                    ut::expect(sim.run(plan) == simulation::Status::analysed);
                    ut::expect(minimal.run(reference_plan) == simulation::Status::analysed);
                    ut::expect(sim.step() == 40u);
                    ut::expect(sim.time() == minimal.time());
                    ut::expect(sim.attempts() == minimal.attempts());
                    ut::expect(sim.rng().state() == minimal.rng().state());
                    auto terminal{phases.last_data()};
                    terminal.time = sim.time();
                    ut::expect(regime.snapshots()[Condition::none].has_value());
                    if (regime.snapshots()[Condition::none])
                        same_data(*regime.snapshots()[Condition::none], terminal);

                    ut::expect(selective.run(selective_plan) == simulation::Status::analysed);
                    for (kmc::ProcessId id{1}; id <= Model::Processes::process_count; ++id)
                        ut::expect(selective.class_counts_enabled(id) ==
                            (Model::Processes::categories()[id - 1] == dealloying::Event::dissolution));
                    ut::expect(selective.time() == sim.time());
                    ut::expect(selective.attempts() == sim.attempts());
                    ut::expect(selective.rng().state() == sim.rng().state());
                    ut::expect(selective_regime.dissolution_flux() == regime.dissolution_flux());
                    ut::expect(selective_regime.maximum_dissolution_flux() == regime.maximum_dissolution_flux());
                    ut::expect(selective_regime.maximum_surface_excess() == regime.maximum_surface_excess());
                    ut::expect(selective_regime.reached_conditions() == regime.reached_conditions());
                    for (auto condition : magic_enum::enum_values<Condition>())
                    {
                        auto const& actual{selective_regime.snapshots()[condition]};
                        auto const& reference{regime.snapshots()[condition]};
                        ut::expect(actual.has_value() == reference.has_value());
                        if (actual and reference) same_data(*actual, *reference);
                    }
                }
        };

        "regime output keeps summary columns and optional pore history"_test = [] {
            using Regime = dealloying::analysis::Regime;
            const auto root{std::filesystem::temp_directory_path() /
                std::format("kinetalis-regime-output-{}",
                    std::chrono::steady_clock::now().time_since_epoch().count())};
            struct Cleanup
            {
                std::filesystem::path path;
                ~Cleanup() { std::error_code error; std::filesystem::remove_all(path, error); }
            } cleanup{root};
            using History = dealloying::analysis::Phases::History;
            for (auto mode : {History::none, History::pore, History::full})
            {
                const bool history{ mode != History::none };
                const bool detailed{ mode == History::full };
                const auto destination{root / (detailed ? "detailed" : history ? "history" : "outcome")};
                TestSimulation sim{make_setup()};
                TestSimulation::AnalysisPlan plan;
                auto& regime{plan.add<Regime>(destination).set({2, 1.0})};
                regime.set_save_pore_history(history).set_save_detailed_history(detailed);
                plan.add<simulation::limit::Steps>().set_limit(4);
                plan.add<simulation::limit::Rejections>().set_limit(4096);
                ut::expect(kmc::requires_class_counts(plan) == detailed);
                ut::expect(sim.run(plan) == simulation::Status::analysed);
                ut::expect(regime.surface_sites().has_value() == detailed);
                ut::expect(std::filesystem::exists(destination / "phases.csv") == history);
                ut::expect(std::filesystem::exists(destination / "surface.csv") == detailed);
                ut::expect(std::filesystem::exists(destination / "event_flux.csv") == detailed);
                const auto summary{utility::csv::Reader(destination / "regimes.csv").read()};
                ut::expect(summary.rows_match_header());
                ut::expect(summary.size() == 2u);
                ut::expect(summary.front().size() == 11u);
                ut::expect(std::filesystem::exists(destination / "surface_excess.csv"));
                if (history)
                {
                    const auto data{utility::csv::Reader(destination / "phases.csv").read()};
                    ut::expect(data.rows_match_header());
                    ut::expect(data.size() == 4u);
                    ut::expect(data.front()[2] == "pore_fraction");
                    ut::expect(data.front()[3] == "pore_correlation_length/nm");
                    ut::expect(data.front().size() == (detailed ? 10u : 4u));
                }
                if (detailed)
                {
                    const auto surface{utility::csv::Reader(destination / "surface.csv").read()};
                    const auto flux{utility::csv::Reader(destination / "event_flux.csv").read()};
                    ut::expect(surface.rows_match_header());
                    ut::expect(surface.front().size() == 4u);
                    ut::expect(flux.rows_match_header());
                    ut::expect(flux.size() > 1u);
                    for (kmc::ProcessId id{1}; id <= Model::Processes::process_count; ++id)
                        ut::expect(sim.class_counts_enabled(id));
                }
            }
        };

        "incremental phase correlations agree with a full neighborhood scan"_test = [] {
            using Phases = dealloying::analysis::Phases;
            struct ReferenceHistory : simulation::Observer<TestSimulation>, EventObserver
            {
                std::string_view name() const override { return "reference_history"; }
                bool observes_snapshots() const override { return false; }
                bool observes_stopping() const override { return false; }
                bool observes_selected() const override { return false; }
                void initialize(TestSimulation const& simulation) override
                {
                    crystal = &simulation.microstate();
                    previous.clear();
                    for (auto site : crystal->sites())
                        previous.push_back(site.element());
                    unchanged.assign(previous.size(), true);
                }
                bool observes_processed() const override { return true; }
                void observe_processed(event::Record const& record) override
                {
                    if (record.outcome != event::Outcome::accepted)
                        return;
                    for (auto site : crystal->sites())
                    {
                        const auto i{ site.index() };
                        if (previous[i] != site.element())
                            unchanged[i] = false;
                        previous[i] = site.element();
                    }
                }
                Model::Microstate const* crystal{};
                std::vector<chemistry::Element> previous;
                std::vector<bool> unchanged;
            };
            for (auto periodic : {math::Axis::none, math::Axis::x | math::Axis::y | math::Axis::z})
            {
                auto setup{make_setup()};
                setup.geometry->periodic_boundaries = periodic;
                TestSimulation simulation{setup};
                simulation::AnalysisPlan<kmc::Simulation<Model>> plan;
                using enum Phases::Phase;
                auto& phases{ plan.add<Phases>() };
                auto& deferred{ plan.add<Phases>() };
                deferred.set_incremental_correlations({pore, solid}).set(Phases::History::none);
                auto& partial{ plan.add<Phases>() };
                partial.set_incremental_correlations({pore, solid, silver}).set(Phases::History::none);
                auto& partial_pristine{ plan.add<Phases>() };
                partial_pristine.set_incremental_correlations({pore, solid, pristine}).set(Phases::History::none);
                auto& history{ plan.add<ReferenceHistory>() };
                auto& surface{plan.add<kmc::observer::Surface>()};
                auto& bonds_only{plan.add<kmc::observer::Surface>().set_count_sites(false)};
                phases.set({1, 1.0});
                auto& detailed{plan.add<dealloying::analysis::Regime>()
                    .set_save_detailed_history(true).set({1, 1.0})};
                plan.set_snapshot_consumer([&](auto const& observer, TestSimulation const& sim) {
                    if (&observer == &detailed)
                    {
                        const auto& data{ detailed.phases().last_data() };
                        for (auto phase : Phases::active_phases)
                        {
                            ut::expect(data.fractions[phase] == phases.last_data().fractions[phase]);
                            ut::expect(data.correlation_lengths[phase] == phases.last_data().correlation_lengths[phase]);
                        }
                        ut::expect(detailed.surface_sites().value_or(0) == surface.sites());
                        ut::expect(detailed.broken_bonds() == surface.bonds());
                    }
                    if (&observer != &phases) return;
                    const auto& crystal{sim.microstate()};
                    for (auto phase : Phases::active_phases)
                    {
                        std::size_t population{}, bonds{};
                        auto belongs = [&](auto site) {
                            if (phase == Phases::Phase::pristine)
                                return site.is_occupied() and history.unchanged[site.index()];
                            return phases.is_phase(site, phase);
                        };
                        for (auto site : crystal.sites())
                            if (belongs(site))
                            {
                                ++population;
                                for (auto neighbor : crystal.neighbors(site)) bonds += belongs(neighbor);
                            }
                        ut::expect(phases.count(phase) == population);
                        ut::expect(phases.correlation_count(phase) == bonds);
                        for (auto const* observer : {&deferred, &partial, &partial_pristine})
                        {
                            ut::expect(observer->count(phase) == population);
                            ut::expect(observer->correlation_count(phase) == bonds);
                        }
                    }
                    for (auto const* observer : {&deferred, &partial, &partial_pristine})
                    {
                        const auto data{ observer->capture(sim) };
                        for (auto phase : Phases::active_phases)
                        {
                            ut::expect(data.fractions[phase] == phases.last_data().fractions[phase]);
                            ut::expect(data.correlation_lengths[phase] == phases.last_data().correlation_lengths[phase]);
                        }
                    }
                    ut::expect(surface.sites() == crystal.surface_atoms());
                    ut::expect(surface.bonds() == crystal.broken_bonds());
                    ut::expect(not bonds_only.counts_sites());
                    ut::expect(bonds_only.bonds() == crystal.broken_bonds());
                });
                plan.add<simulation::limit::Steps>().set_limit(40);
                plan.add<simulation::limit::Rejections>().set_limit(4096);

                ut::expect(simulation.run(plan) == simulation::Status::analysed);
                ut::expect(simulation.step() == simulation::Step{40});

                auto const& crystal{ simulation.microstate() };
                auto is_phase = [&](auto site, Phases::Phase phase) {
                    switch (phase)
                    {
                        case Phases::Phase::pore: return site.is_vacant();
                        case Phases::Phase::solid: return site.is_occupied();
                        case Phases::Phase::pristine:
                            return site.is_occupied() and history.unchanged[site.index()];
                        case Phases::Phase::silver: return site.element() == chemistry::Element::Ag;
                    }
                    return false;
                };
                for (auto phase : Phases::active_phases)
                {
                    std::size_t count{}, correlation{};
                    for (auto site : crystal.sites())
                        if (is_phase(site, phase))
                        {
                            ++count;
                            for (auto neighbor : crystal.neighbors(site))
                                correlation += is_phase(neighbor, phase);
                        }

                    for (auto site : crystal.sites())
                        ut::expect(phases.is_phase(site, phase) == is_phase(site, phase));
                    ut::expect(phases.count(phase) == count);
                    ut::expect(phases.correlation_count(phase) == correlation);
                }
            }
        };

        "event flux resolves physical categories from process identities"_test = [] {
            TestSimulation simulation{ make_setup() };
            simulation::AnalysisPlan<kmc::Simulation<Model>> plan;
            auto& flux{ plan.add<dealloying::analysis::EventFlux>() };
            flux.set({ .min_snapshot_step = 1, .snapshot_scale_factor = 1.0 });
            plan.add<simulation::limit::Steps>().set_limit(40);
            plan.add<simulation::limit::Rejections>().set_limit(4096);

            ut::expect(kmc::requires_class_counts(plan));
            ut::expect(simulation.run(plan) == simulation::Status::analysed);
            ut::expect(not plan.get<simulation::limit::Rejections>().stop_requested(simulation));
            auto const& data{ flux.last_data() };
            ut::expect(data[dealloying::Event::dissolution].maximum > Rate{});
            ut::expect(data[dealloying::Event::deposition].maximum == Rate{});
        };

        "lazy event flux matches direct residence-time integration"_test = [] {
            using dealloying::Event;
            struct DirectFlux : kmc::Observer<TestSimulation>
            {
                TestSimulation const* sim{};
                kmc::Time previous{};
                physics::quantity::TimeDifference elapsed{};
                enums::array<Event, physics::SignedNumber> integral{};
                enums::array<Event, kmc::Rate> value{}, maximum{};
                std::string_view name() const override { return "direct_flux"; }
                bool observes_selected() const override { return true; }
                bool requires_class_counts(kmc::ProcessId) const override { return true; }
                void initialize(TestSimulation const& simulation) override
                {
                    sim = &simulation;
                    previous = sim->time();
                }
                void observe_selected(kmc::event::Record const&) override
                {
                    const auto dt{sim->time() - previous};
                    previous = sim->time();
                    elapsed += dt;
                    const auto& classes{sim->kinetics().kinetic_classes()};
                    const auto& counts{sim->class_counts()};
                    for (std::size_t key{1}; key < classes.size(); ++key)
                        if (counts[key] and classes[key].is_initialized())
                            integral[Model::Processes::categories()[classes[key].process - 1]] +=
                                counts[key] * classes[key].rate * dt;
                }
                void snapshot(TestSimulation const&) override
                {
                    if (elapsed <= physics::quantity::TimeDifference{}) return;
                    for (auto event : magic_enum::enum_values<Event>())
                    {
                        value[event] = (integral[event] / elapsed).as<kmc::Rate>();
                        maximum[event] = std::max(maximum[event], value[event]);
                    }
                    elapsed = {};
                    integral = {};
                }
            };
            TestSimulation simulation{make_setup()};
            TestSimulation minimal{make_setup()};
            TestSimulation::AnalysisPlan plan, reference_plan;
            auto& direct{plan.add<DirectFlux>().set({7, 1.0})};
            auto& flux{plan.add<dealloying::analysis::EventFlux>().set({7, 1.0})};
            enums::array<Event, dealloying::analysis::EventFlux*> selective_fluxes{};
            for (auto event : magic_enum::enum_values<Event>())
            {
                if (event == Event::none) continue;
                auto& selective_flux{plan.add<dealloying::analysis::EventFlux>().set(event).set({7, 1.0})};
                selective_fluxes[event] = &selective_flux;
                for (kmc::ProcessId id{1}; id <= Model::Processes::process_count; ++id)
                    ut::expect(selective_flux.requires_class_counts(id) ==
                        (Model::Processes::categories()[id - 1] == event));
            }
            plan.add<simulation::limit::Steps>().set_limit(100);
            reference_plan.add<simulation::limit::Steps>().set_limit(100);
            plan.add<simulation::limit::Rejections>().set_limit(4096);
            reference_plan.add<simulation::limit::Rejections>().set_limit(4096);
            std::stop_source stop;
            plan.set_snapshot_consumer([&](auto const& observer, TestSimulation const& sim) {
                for (auto event : magic_enum::enum_values<Event>())
                    if (event != Event::none and &observer == selective_fluxes[event])
                    {
                        const auto& data{selective_fluxes[event]->last_data()};
                        ut::expect(data[event].value == flux.last_data()[event].value);
                        ut::expect(data[event].maximum == flux.last_data()[event].maximum);
                        for (auto other : magic_enum::enum_values<Event>())
                            if (other != event)
                                ut::expect(not data[other].value.has_value());
                    }
                if (&observer != &flux or sim.step() == 0) return;
                for (auto event : magic_enum::enum_values<dealloying::Event>())
                {
                    if (event == dealloying::Event::none) continue;
                    auto const& data{flux.last_data()[event]};
                    ut::expect(data.value.has_value());
                    if (not data.value) continue;
                    const double expected{direct.value[event].value()};
                    ut::expect(std::abs(data.value->value() - expected) <=
                        1.e-10 * std::abs(expected));
                    ut::expect(std::abs(data.maximum.value() - direct.maximum[event].value()) <=
                        1.e-10 * std::abs(direct.maximum[event].value()));
                }
                if (sim.step() == 14) stop.request_stop();
            });
            ut::expect(simulation.run(plan, stop.get_token()) == simulation::Status::paused);
            ut::expect(simulation.run(plan) == simulation::Status::analysed);
            ut::expect(minimal.run(reference_plan) == simulation::Status::analysed);
            ut::expect(simulation.time() == minimal.time());
            ut::expect(simulation.rng().state() == minimal.rng().state());
            ut::expect(simulation.attempts() == minimal.attempts());
        };

        "independent arrest flux checks only complete fixed windows"_test = [] {
            using Regime = study::dealloying::analysis::Regime;
            for (const auto limit : { 5u, 12u })
            {
                auto setup{ make_setup() };
                TestSimulation simulation{ setup };
                simulation::AnalysisPlan<TestSimulation> plan;
                auto& regime{ plan.add<Regime>().set({ 3, 1.0 }) };
                // A threshold above one makes the first positive full window
                // trigger deterministically, irrespective of the kinetics.
                regime.set_stop_conditions(Condition::arrested)
                    .set_threshold(Condition::arrested, 1.1);
                auto& arrest{ plan.add<Regime::ArrestFlux>(regime).set({ 7, 1.0 }) };
                plan.add<simulation::limit::Steps>().set_limit(limit);
                plan.add<simulation::limit::Rejections>().set_limit(4096);

                ut::expect(kmc::requires_class_counts(plan));
                ut::expect(simulation.run(plan) == simulation::Status::analysed);
                if (limit < 7)
                {
                    ut::expect(simulation.step() == limit);
                    ut::expect(not regime.has_reached(Condition::arrested));
                    ut::expect(not regime.relative_dissolution_flux().has_value());
                    ut::expect(not arrest.relative_flux(dealloying::Event::dissolution).has_value());
                }
                else
                {
                    ut::expect(simulation.step() == 7u);
                    ut::expect(regime.has_reached(Condition::arrested));
                    auto const& snapshot{ regime.snapshots()[Condition::arrested] };
                    ut::expect(snapshot.has_value());
                    if (snapshot) ut::expect(snapshot->step == 7u);
                }
            }
        };

        "regime arrest detection enables kinetic-class counts on demand"_test = [] {
            using Regime = study::dealloying::analysis::Regime;

            simulation::AnalysisPlan<kmc::Simulation<Model>> plain;
            auto& plain_regime{ plain.add<Regime>() };
            ut::expect(not kmc::requires_class_counts(plain));
            plain_regime.set_marker_conditions(Regime::Condition::porous);
            ut::expect(not kmc::requires_class_counts(plain));

            simulation::AnalysisPlan<kmc::Simulation<Model>> marker_only;
            marker_only.add<Regime>().set_marker_conditions(Regime::Condition::arrested);
            ut::expect(kmc::requires_class_counts(marker_only));

            simulation::AnalysisPlan<kmc::Simulation<Model>> stopping;
            auto& regime{ stopping.add<Regime>() };
            regime.set_stop_conditions(Regime::Condition::arrested)
                .set_threshold(Regime::Condition::arrested, 0.0);
            stopping.add<simulation::limit::Steps>().set_limit(5);
            stopping.add<simulation::limit::Rejections>().set_limit(4096);
            ut::expect(kmc::requires_class_counts(stopping));

            auto setup{ make_setup() };
            TestSimulation simulation{ setup };
            ut::expect(not simulation.class_counts_enabled());
            ut::expect(simulation.run(stopping) == simulation::Status::analysed);
            ut::expect(not stopping.get<simulation::limit::Rejections>().stop_requested(simulation));
            ut::expect(simulation.class_counts_enabled());
            std::vector<std::size_t> counts(simulation.class_counts().size());
            for (lattice::Index index{}; index < simulation.microstate().size(); ++index)
                for (SlotId slot{}; slot < Model::slots_per_site; ++slot)
                    if (auto key = simulation.slot_class_key(index, slot); key != 0)
                        if (simulation.class_counts_enabled(simulation.kinetics().kinetic_classes()[key].process))
                            ++counts.at(key);
            ut::expect(counts == simulation.class_counts());
        };
    };
}

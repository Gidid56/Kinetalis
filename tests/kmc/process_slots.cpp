#include "kmc/simulation.h"
#include "kmc/processes.h"
#include "kmc/transition.h"
#include "simulation/analysis_plan.h"
#include "simulation/limits.h"
#include "microstate/element/elements.h"

#include <boost/ut.hpp>
#include <array>
#include <optional>
#include <algorithm>
#include <cstddef>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace ut = boost::ut;
using namespace boost::ut::literals;
using namespace physics::unit::literals;

namespace
{
    using namespace kmc;
    using chemistry::Element;
    using Elements = microstate::Elements<>;
    using Site = Elements::Site;
    enum class Category { none, diffusion, dissolution, deposition };

    struct CategoryOnly : transition::Removal<Element::Ag>
    {
        static constexpr auto category{ Category::dissolution };
    };
    static_assert(kmc::IsProcess<CategoryOnly, Elements>);
    static_assert(kmc::process_name<CategoryOnly>() == "dissolution");

    // Test-only processes: execution leaves the lattice unchanged so that
    // every selected slot can be checked against the original homogeneous layout.
    struct SiteProbe
    {
        static constexpr std::string_view name{ "site_probe" };
        static constexpr Category category{ Category::dissolution };
        static constexpr auto slot_layout{ kmc::SlotLayout::site };
        static constexpr std::size_t slot_count{ 2 };

        bool enabled{ true };
        bool slot_enabled{ true };
        std::size_t* source_checks{};

        bool has_slot(Site const&, SlotId slot) const { return slot_enabled and slot == 0; }

        bool is_candidate(Site const&) const
        {
            if (source_checks) ++*source_checks;
            return enabled;
        }
        void execute(std::span<lattice::Neighborhood const>, Elements&) const {}
        std::string settings() const { return "site probe"; }
    };

    struct NeighborProbe
    {
        static constexpr std::string_view name{ "neighbor_probe" };
        static constexpr Category category{ Category::diffusion };
        static constexpr auto slot_layout{ kmc::SlotLayout::neighbor };
        static constexpr std::size_t slot_count{ 3 };

        bool enabled{ true };
        std::size_t* source_checks{};

        bool has_slot(Site const&, SlotId slot) const
        {
            return slot < 2;
        }

        bool is_candidate(Site const&) const
        {
            if (source_checks) ++*source_checks;
            return enabled;
        }
        void execute(std::span<lattice::Neighborhood const>, Elements&) const {}
        std::string settings() const { return "neighbor probe"; }
    };

    struct SparseProbe
    {
        static constexpr std::string_view name{ "sparse_probe" };
        static constexpr Category category{ Category::deposition };
        static constexpr auto slot_layout{ kmc::SlotLayout::site };
        static constexpr std::size_t slot_count{ 5 };

        bool enabled{ true };
        std::size_t* source_checks{};

        // Slots 0, 1 and 2 never exist. Sites of different parity have
        // different valid local slots; the overall slot layout stays fixed.
        bool has_slot(Site const& source, SlotId slot) const
        {
            return slot == (source.index() % 2 == 0 ? 3u : 4u);
        }

        bool is_candidate(Site const&) const
        {
            if (source_checks) ++*source_checks;
            return enabled;
        }
        void execute(std::span<lattice::Neighborhood const>, Elements&) const {}
        std::string settings() const { return "sparse probe"; }
    };

    static_assert(kmc::IsProcess<SiteProbe, Elements>);
    static_assert(kmc::IsProcess<NeighborProbe, Elements>);
    static_assert(kmc::IsProcess<SparseProbe, Elements>);

    using Probes = kmc::Processes<SiteProbe, NeighborProbe, SparseProbe>;
    static_assert(Probes::slot_count == 10);
    static_assert(not Probes::supports_rejection<Elements>);

    struct RejectingProbe : SiteProbe
    {
        bool is_rejected(event::Location const&, Elements const&) const { return true; }
    };
    static_assert(kmc::Processes<NeighborProbe, RejectingProbe>::supports_rejection<Elements>);

    struct ProbeKinetics : Kinetics
    {
        Rate rate_per_key{ 1_Hz };

        struct Descriptor { Category event; };

        Descriptor classify(auto const& process, event::Location const&, Elements const&) const
        {
            return { process.category };
        }

        RateClassKey key(Descriptor descriptor) const
        {
            return static_cast<RateClassKey>(std::to_underlying(descriptor.event));
        }

        Descriptor descriptor(RateClassKey key) const
        {
            return { static_cast<Category>(key) };
        }

        std::size_t number_keys() const noexcept { return 4; }

        Rate rate(Descriptor descriptor) const
        {
            return key(descriptor) * rate_per_key;
        }
        void refresh_rates() {}
        std::string settings() const { return "slot-layout probe"; }
    };

    using ProbeModel = Model<Elements, ProbeKinetics, Probes>;
    using ProbeSimulation = kmc::Simulation<ProbeModel>;
    static_assert(not ProbeSimulation::supports_rejection);
    static_assert(ProbeSimulation::slot_storage_bytes_per_site == Probes::slot_count * sizeof(RateClassKey));

    std::vector<RateClassKey> logical_slot_keys(ProbeSimulation const& simulation)
    {
        std::vector<RateClassKey> keys;
        for (auto const& site : simulation.microstate().sites())
            for (SlotId slot{}; slot < Probes::slot_count; ++slot)
                keys.push_back(simulation.slot_class_key(site.index(), slot));
        return keys;
    }

    simulation::Setup<ProbeModel> make_probe_setup()
    {
        simulation::Setup<ProbeModel> setup;
        setup.seed = simulation::Seed{ 1, 2, 3, 4, 5, 6, 7, 8 };
        setup.geometry.emplace(lattice::Specification{
            .unit_cell = lattice::UnitCell::conventional<lattice::Bravais::cF>(400_pm),
            .scale = lattice::Parameters::all(1600_pm),
            .periodic_boundaries = math::Axis::x | math::Axis::y | math::Axis::z });
            setup.initialize = [](lattice::SharedGeometry geometry, simulation::RNG&) {
                Elements crystal{ std::move(geometry) };
                crystal.fill(Element::Au);
                return crystal;
            };
            return setup;
            }
            struct SelectedSlots final : simulation::Observer<ProbeSimulation>, EventObserver
            {
            std::array<std::size_t, 4> selected{};
            std::array<std::size_t, 2> neighbor_slots{};
            std::array<std::size_t, 2> sparse_slots{};
            std::string_view name() const override { return "selected-slots"; }
            void initialize(ProbeSimulation const& simulation) override
            {
            lattice_ = &simulation.microstate();
            }
            bool observes_selected() const override { return true; }
            void observe_selected(event::Record const& record) override
            {
            const auto key{ static_cast<std::size_t>(record.class_key) };
            ut::expect(key < selected.size());
            if (key >= selected.size()) return;
            ut::expect(record.process == (key == 1 ? 2u : key == 2 ? 1u : 3u));
            ut::expect(record.outcome == event::Outcome::accepted);
            ut::expect(record.sites().front() == record.location().source());
            ++selected[key];
            if (record.process == 1)
            ut::expect(ut::eq(record.sites().size(), std::size_t{ 1 }));
            else if (record.process == 2)
            {
            ut::expect(ut::eq(record.sites().size(), std::size_t{ 2 }));
            if (record.sites().size() != 2) return;
            auto neighbors{ lattice_->geometry().neighbors(record.location().source()) };
            auto it{ neighbors.begin() };
            auto const first{ *it++ };
            auto const second{ *it };
            if (record.sites()[1] == first)
            ++neighbor_slots[0];
            else if (record.sites()[1] == second)
            ++neighbor_slots[1];
            else
            ut::expect(false) << "selected neighbor is not a decoded slot";
            }
            else if (record.process == 3)
            {
            ut::expect(ut::eq(record.sites().size(), std::size_t{ 1 }));
            ++sparse_slots[record.location().source() % 2];
            }
            }
            private:
            Elements const* lattice_{};
            };
            struct StopAndCount final : kmc::Observer<ProbeSimulation>
            {
            std::string_view name() const override { return "stop-and-count"; }
            bool requires_class_counts(kmc::ProcessId) const override { return true; }
            bool observes_stopping() const override { return true; }
            bool stop_requested(ProbeSimulation const&) const override { return true; }
            };
            void enable_class_counts(ProbeSimulation& simulation)
            {
            simulation::AnalysisPlan<kmc::Simulation<ProbeModel>> plan;
            plan.add<StopAndCount>();
            ut::expect(simulation.run(plan) == simulation::Status::analysed);
            ut::expect(simulation.class_counts_enabled());
            }
            ut::suite<"kmc.process_slots"> process_slot_tests = [] {
            "elementary transitions compose ordered endpoint occupations"_test = [] {
                static_assert(microstate::vacancy<Element> == Element::none);
                using Remove = transition::Removal<Element::Ag>;
                using Insert = transition::Insertion<Element::Ag>;
                using Move = transition::Diffusion<Element::Ag>;
                using RemovePair = transition::Pair<Remove, Remove>;
                using InsertMixed = transition::Pair<Insert, transition::Insertion<Element::Au>>;
                static_assert(std::same_as<Move, transition::Pair<Remove, Insert>>);
                static_assert(Remove::to == Element::none and Insert::from == Element::none);
                static_assert(Move::is_exchange and not Move::symmetric);
                static_assert(RemovePair::symmetric and not RemovePair::is_exchange);
                static_assert(not InsertMixed::symmetric);
                static_assert(RemovePair::population_change(Element::Ag) == -2);
                static_assert(Move::population_change(Element::Ag) == 0);

                Elements state{ make_probe_setup().create_geometry() };
                ut::expect(transition::format(Remove{}, state) == "Ag -> *");
                ut::expect(transition::format(Insert{}, state) == "* -> Ag");
                ut::expect(transition::format(Move{}, state) == "Ag + * -> * + Ag");
                ut::expect(transition::format(RemovePair{}, state) == "Ag + Ag -> * + *");
                ut::expect(transition::format(InsertMixed{}, state) == "* + * -> Ag + Au");
                state.fill(Element::none);
                const auto source{ state.geometry().neighbors(0) };
                const auto target{ state.geometry().neighbors(source[0]) };
                const std::array endpoints{ source, target };
                const event::Location forward{ source.index(), target.index() };
                const event::Location reverse{ target.index(), source.index() };
                ut::expect(Insert{}.is_candidate(state.site(source.index())));
                ut::expect(not Remove{}.is_candidate(state.site(source.index())));
                ut::expect(InsertMixed{}.is_candidate(state.site(source.index())));
                ut::expect(InsertMixed{}.is_candidate(forward, state));
                ut::expect(InsertMixed{}.is_candidate(reverse, state));

                Insert{}.execute(std::span{endpoints}.first(1), state);
                ut::expect(state.occupation(source.index()) == Element::Ag);
                ut::expect(not Insert{}.is_candidate(state.site(source.index())));
                ut::expect(not InsertMixed{}.is_candidate(state.site(source.index())));
                ut::expect(not InsertMixed{}.is_candidate(reverse, state));
                ut::expect(Move{}.is_candidate(state.site(source.index())));
                ut::expect(Move{}.is_candidate(forward, state));
                Move{}.execute(endpoints, state);
                ut::expect(state.site(source.index()).occupation() == Element::none);
                ut::expect(state.site(target.index()).occupation() == Element::Ag);
                ut::expect(state.coordination(source.index()) == 1u);
                ut::expect(state.coordination(target.index()) == 0u);
                ut::expect(not Move{}.is_candidate(forward, state));
                ut::expect(Move{}.is_candidate(reverse, state));

                Insert{}.execute(std::span{endpoints}.first(1), state);
                ut::expect(RemovePair{}.is_candidate(forward, state));
                ut::expect(not RemovePair{}.is_candidate(reverse, state));
                RemovePair{}.execute(endpoints, state);
                ut::expect(state.number_atoms() == 0u);
                ut::expect(state.coordination(source.index()) == 0u);
                ut::expect(state.coordination(target.index()) == 0u);
            };

            "packed removal and diffusion use a single occupation-selected channel"_test = [] {
                using Remove = transition::Removal<Element::Ag, Element::Au>;
                using Move = transition::Diffusion<Element::Ag, Element::Au>;
                using AnyRemove = transition::AnyRemoval<Element>;
                using AnyMove = transition::Diffusion<>;
                static_assert(microstate::IsSpecies<Element::Ag>);
                static_assert(not microstate::IsSpecies<Element::none>);
                static_assert(transition::IsSpeciesSet<Element::Ag>);
                static_assert(transition::IsSpeciesSet<Element::Ag, Element::Au>);
                static_assert(not transition::IsSpeciesSet<>);
                static_assert(not transition::IsSpeciesSet<Element::Ag, Element::none>);
                static_assert(not transition::IsSpeciesSet<Element::Ag, 1u>);
                static_assert(not transition::IsSpeciesSet<1, 1u>);
                using AgAu = transition::SpeciesPair<Element::Ag, Element::Au>;
                using AuAg = transition::SpeciesPair<Element::Au, Element::Ag>;
                using AuAu = transition::SpeciesPair<Element::Au, Element::Au>;
                static_assert(not transition::IsPairSet<>);
                static_assert(transition::IsPairSet<AgAu, AuAu>);
                static_assert(not transition::IsPairSet<AgAu, AuAg>);
                static_assert(not transition::IsPairSet<AgAu, AgAu>);
                static_assert(Remove::slot_count == 1);
                static_assert(Move::is_exchange and not Move::symmetric);
                static_assert(AnyMove::is_exchange and not AnyMove::symmetric);
                static_assert(Move::population_change(Element::Ag) == 0);
                static_assert(AnyMove::population_change(Element::Ag) == 0);
                static_assert(AnyMove::population_change(1u) == 0);
                static_assert(Remove::population_change(Element::Ag, Element::Ag) == -1);
                static_assert(Remove::population_change(Element::Ag, Element::Au) == 0);

                Elements state{ make_probe_setup().create_geometry() };
                ut::expect(transition::format(Remove{}, state) == "Ag -> *\nAu -> *");
                ut::expect(transition::format(Move{}, state) == "Ag + * -> * + Ag\nAu + * -> * + Au");
                ut::expect(transition::format(AnyMove{}, state) == "occupied + * -> * + occupied");
                ut::expect(transition::format(AnyRemove{}, state) == "occupied -> *");
                state.fill(Element::none);
                const auto source{ state.geometry().neighbors(0) };
                const auto target{ state.geometry().neighbors(source[0]) };
                const std::array endpoints{ source, target };
                const event::Location location{ source.index(), target.index() };
                ut::expect(not Remove{}.is_candidate(state.site(source.index())));
                ut::expect(not AnyMove{}.is_candidate(state.site(source.index())));
                ut::expect(not AnyRemove{}.is_candidate(state.site(source.index())));

                for (auto species : {Element::Ag, Element::Au})
                {
                    state.set_occupation(source, species);
                    ut::expect(Remove{}.is_candidate(state.site(source.index())));
                    ut::expect(Move{}.is_candidate(state.site(source.index())));
                    ut::expect(Move{}.is_candidate(location, state));
                    Move{}.execute(endpoints, state);
                    ut::expect(state.occupation(source.index()) == Element::none);
                    ut::expect(state.occupation(target.index()) == species);
                    ut::expect(state.coordination(source.index()) == 1u);
                    ut::expect(not Move{}.is_candidate(location, state));
                    Remove{}.execute(std::span{endpoints}.last(1), state);
                    ut::expect(state.number_atoms() == 0u);
                    ut::expect(state.coordination(source.index()) == 0u);
                }

                state.set_occupation(source, Element::Cu);
                ut::expect(not Remove{}.is_candidate(state.site(source.index())));
                ut::expect(not Move{}.is_candidate(state.site(source.index())));
                ut::expect(AnyRemove{}.is_candidate(state.site(source.index())));
                ut::expect(AnyMove{}.is_candidate(state.site(source.index())));
                ut::expect(AnyMove{}.is_candidate(location, state));
                AnyMove{}.execute(endpoints, state);
                ut::expect(state.occupation(target.index()) == Element::Cu);
                ut::expect(not AnyMove{}.is_candidate(location, state));
                AnyRemove{}.execute(std::span{endpoints}.last(1), state);
                ut::expect(state.number_atoms() == 0u);
            };

            "shared slot population differences match logical slots"_test = [] {
                using Record = kmc::SharedSlots<std::uint8_t, 12>;
                Record first, same, fewer, other, empty;
                for (auto slot : {0u, 3u, 8u, 11u}) first.set(slot, 3);
                for (auto slot : {1u, 2u, 9u, 10u}) same.set(slot, 3);
                fewer.set(0, 3); fewer.set(11, 3);
                other.set(4, 7); other.set(9, 7); other.set(11, 7);
                const std::array records{first, same, fewer, other, empty};
                for (auto const& before : records)
                    for (auto const& after : records)
                    {
                        std::array<std::ptrdiff_t, 8> expected{}, actual{};
                        for (SlotId slot{}; slot < Record::slot_count; ++slot)
                        {
                            if (auto key{before.key(slot)}) --expected[key];
                            if (auto key{after.key(slot)}) ++expected[key];
                        }
                        std::size_t changes{};
                        before.population_changes(after, [&](auto key, auto delta) {
                            actual[key] += delta;
                            ++changes;
                        });
                        ut::expect(actual == expected);
                        ut::expect(changes <= 2u);
                        if (expected == decltype(expected){}) ut::expect(changes == 0u);
                    }
            };

            "process labels fall back to their category"_test = [] {
                Elements state{ make_probe_setup().create_geometry() };
                kmc::Processes<CategoryOnly> processes;
                ut::expect(processes.name(1) == "dissolution");
                ut::expect(processes.settings(state) == "[dissolution]\nAg -> *\n\n");
                ut::expect(kmc::process_name<SiteProbe>() == "site_probe");
            };

            "three processes have contiguous, correctly decoded local slot ranges"_test = [] {
            Probes processes;
            std::vector<std::size_t> offsets;
            std::vector<Category> types;
            processes.for_each([&](auto const& process, std::size_t offset, ProcessId) {
            offsets.push_back(offset);
            types.push_back(std::remove_cvref_t<decltype(process)>::category);
        });

            ut::expect(offsets == std::vector<std::size_t>{ 0, 2, 5 });
            ut::expect(types == std::vector<Category>{
                SiteProbe::category, NeighborProbe::category, SparseProbe::category });

            for (SlotId slot{}; slot < Probes::slot_count; ++slot)
            {
                const auto expected_type{ slot < 2 ? SiteProbe::category
                    : slot < 5 ? NeighborProbe::category : SparseProbe::category };
                const auto expected_local{ slot < 2 ? slot : slot < 5 ? slot - 2 : slot - 5 };

                std::size_t visited{};
                processes.visit(slot, [&](auto const& process, SlotId local_slot, ProcessId) {
                    ++visited;
                    ut::expect(std::remove_cvref_t<decltype(process)>::category == expected_type);
                    ut::expect(ut::eq(local_slot, expected_local));
                });
                ut::expect(ut::eq(visited, std::size_t{ 1 }));
            }

        };

        "location uses site indices and single-site processes use defaults"_test = [] {
            simulation::RNG rng;
            auto lattice{ make_probe_setup().create_microstate(rng) };
            auto source{ lattice.site(0) };
            auto neighbor{ *lattice.neighbors(source).begin() };

            const event::Location single{ source.index() };
            const event::Location pair{ source.index(), neighbor.index() };
            ut::expect(ut::eq(single.sites().size(), std::size_t{ 1 }));
            ut::expect(ut::eq(pair.sites().size(), std::size_t{ 2 }));
            ut::expect(single.source() == source.index());
            ut::expect(pair.sites()[1] == neighbor.index());

            SiteProbe process;
            auto location{ kmc::slot_location<SiteProbe>(source.index(), 0) };
            ut::expect(ut::eq(location.sites().size(), std::size_t{ 1 }));
            ut::expect(location.source() == source.index());
            const auto neighbors{ source.neighbors() };
            const auto resolved_single{ kmc::slot_location<SiteProbe>(neighbors, 0) };
            const auto resolved_pair{ kmc::slot_location<NeighborProbe>(neighbors, 0) };
            ut::expect(resolved_single.size() == 1u);
            ut::expect(resolved_single.source() == source.index());
            ut::expect(resolved_pair.size() == 2u);
            ut::expect(resolved_pair.source() == source.index());
            ut::expect(resolved_pair.sites()[1] == neighbors[0]);
            ut::expect(kmc::is_location_candidate(process, location, lattice));
            ut::expect(not kmc::is_rejected(process, location, lattice));
        };

        "bounded slots only check process-specific availability"_test = [] {
            simulation::RNG rng;
            auto lattice{ make_probe_setup().create_microstate(rng) };
            const auto source{ lattice.site(0) };
            const NeighborProbe process;
            const auto neighbors{ source.neighbors() };
            const auto count{ std::min<std::size_t>(NeighborProbe::slot_count, neighbors.size()) };
            for (SlotId slot{}; slot < count; ++slot)
            {
                ut::expect(kmc::is_slot_candidate(process, source, slot) == (slot < 2));
                ut::expect(kmc::is_slot_candidate(process, source, slot) ==
                    kmc::has_slot(process, source, slot));
            }
            ut::expect(not kmc::has_slot(process, source, NeighborProbe::slot_count));
        };

        "selected locations use the resolved source neighborhood"_test = [] {
            struct OrderedProbe : NeighborProbe
            {
                bool has_slot(Site const&, SlotId) const { return true; }
            };

            simulation::RNG rng;
            auto lattice{make_probe_setup().create_microstate(rng)};
            Processes<SiteProbe, OrderedProbe> processes;
            const auto source{lattice::Index{0}};
            const auto neighbors{lattice.geometry().neighbors(source)};
            processes.visit(SiteProbe::slot_count, [&](auto const& process, SlotId slot, ProcessId id) {
                const auto record{ kmc::make_record(process, slot, id, neighbors, lattice, 1) };
                ut::expect(record.location().source() == source);
                ut::expect(record.sites().size() == 2u);
                ut::expect(record.sites()[1] == neighbors[0]);
            });

            processes.visit(0, [&](auto const& process, SlotId slot, ProcessId id) {
                const auto single{ kmc::make_record(process, slot, id, neighbors, lattice, 2) };
                ut::expect(single.location().source() == source);
                ut::expect(single.sites().size() == 1u);
            });
        };

        "source eligibility short-circuits across processes"_test = [] {
            Probes processes;
            std::array<std::size_t, 3> checks{};
            processes.get<SiteProbe>().source_checks = &checks[0];
            processes.get<NeighborProbe>().source_checks = &checks[1];
            processes.get<SparseProbe>().source_checks = &checks[2];

            simulation::RNG rng;
            auto lattice{ make_probe_setup().create_microstate(rng) };
            auto source{ lattice.site(0) };

            ut::expect(processes.is_candidate(source));
            ut::expect(checks == std::array<std::size_t, 3>{ 1, 0, 0 });

            checks.fill(0);
            processes.get<SiteProbe>().enabled = false;
            ut::expect(processes.is_candidate(source));
            ut::expect(checks == std::array<std::size_t, 3>{ 1, 1, 0 });

            checks.fill(0);
            processes.get<NeighborProbe>().enabled = false;
            ut::expect(processes.is_candidate(source));
            ut::expect(checks == std::array<std::size_t, 3>{ 1, 1, 1 });

            checks.fill(0);
            processes.get<SparseProbe>().enabled = false;
            ut::expect(not processes.is_candidate(source));
            ut::expect(checks == std::array<std::size_t, 3>{ 1, 1, 1 });
        };

        "source predicates are evaluated once per site and process"_test = [] {
            auto setup{ make_probe_setup() };
            std::array<std::size_t, 3> checks{};
            setup.model.processes().get<SiteProbe>().source_checks = &checks[0];
            setup.model.processes().get<NeighborProbe>().source_checks = &checks[1];
            setup.model.processes().get<SparseProbe>().source_checks = &checks[2];

            ProbeSimulation simulation{ setup };
            auto const n{ simulation.microstate().sites().size() };
            for (auto const count : checks)
                ut::expect(ut::eq(count, n));
        };

        "source-candidate aggregation and inactive blocks preserve homogeneous keys"_test = [] {
            auto setup{ make_probe_setup() };
            auto& processes{ setup.model.processes() };

            simulation::RNG rng;
            auto lattice{ setup.create_microstate(rng) };
            auto source{ lattice.site(0) };
            auto has_source_candidate = [&] {
                return processes.is_candidate(source);
            };
            ut::expect(has_source_candidate());

            processes.get<SiteProbe>().enabled = false;
            ut::expect(has_source_candidate());
            processes.get<NeighborProbe>().enabled = false;
            ut::expect(has_source_candidate());

            // Only SparseProbe remains; the first five slots are inactive
            // even though their positions remain allocated at every site.
            ProbeSimulation sparse_only{ setup };
            auto const& keys{ logical_slot_keys(sparse_only) };
            for (auto const& site : sparse_only.microstate().sites())
            {
                const auto first{ static_cast<std::size_t>(site.index()) * Probes::slot_count };
                for (SlotId slot{}; slot < 8; ++slot)
                    ut::expect(ut::eq(keys.at(first + slot), RateClassKey{}));
                ut::expect(ut::eq(keys.at(first + 8), site.index() % 2 == 0 ? RateClassKey{ 3 } : RateClassKey{}));
                ut::expect(ut::eq(keys.at(first + 9), site.index() % 2 == 1 ? RateClassKey{ 3 } : RateClassKey{}));
            }
            ut::expect(not sparse_only.class_counts_enabled());
            enable_class_counts(sparse_only);
            ut::expect(ut::eq(sparse_only.class_counts().at(3), sparse_only.microstate().sites().size()));

            processes.get<SparseProbe>().enabled = false;
            ut::expect(not has_source_candidate());
            ProbeSimulation empty{ setup };
            ut::expect(ut::eq(empty.rate_tree().rate_sum().value(), 0.0));
            ut::expect(ut::eq(empty.class_counts().at(1), std::size_t{}));
            ut::expect(ut::eq(empty.class_counts().at(2), std::size_t{}));
            ut::expect(ut::eq(empty.class_counts().at(3), std::size_t{}));
            for (auto const key : logical_slot_keys(empty))
                ut::expect(ut::eq(key, RateClassKey{}));
            for (auto const& site : empty.microstate().sites())
                ut::expect(not empty.source_eligible(site.index()));

            simulation::AnalysisPlan<kmc::Simulation<ProbeModel>> plan;
            ut::expect(empty.run(plan) == simulation::Status::exhausted);
        };

        "source-eligible sites remain candidates without valid slots"_test = [] {
            auto setup{ make_probe_setup() };
            setup.model.processes().get<SiteProbe>().slot_enabled = false;
            setup.model.processes().get<NeighborProbe>().enabled = false;
            setup.model.processes().get<SparseProbe>().enabled = false;

            ProbeSimulation simulation{ setup };
            for (auto const& site : simulation.microstate().sites())
                ut::expect(simulation.source_eligible(site.index()));
            for (auto const key : logical_slot_keys(simulation))
                ut::expect(ut::eq(key, RateClassKey{}));
            ut::expect(simulation.rate_tree().rate_sum() == Rate{});
        };

        "zero-rate slots still have valid source candidates"_test = [] {
            auto setup{ make_probe_setup() };
            setup.model.kinetics().rate_per_key = Rate{};
            ProbeSimulation simulation{ setup };

            auto const site_count{ simulation.microstate().sites().size() };
            for (auto const& site : simulation.microstate().sites())
                ut::expect(simulation.source_eligible(site.index()));

            enable_class_counts(simulation);
            ut::expect(ut::eq(simulation.class_counts().at(2), site_count));
            ut::expect(simulation.kinetics().kinetic_classes().at(2).rate == Rate{});
            ut::expect(simulation.rate_tree().rate_sum() == Rate{});

            simulation::AnalysisPlan<kmc::Simulation<ProbeModel>> plan;
            ut::expect(simulation.run(plan) == simulation::Status::exhausted);
        };

        "homogeneous class-key slots preserve permanently absent geometries"_test = [] {
            ProbeSimulation simulation{ make_probe_setup() };
            auto const& lattice{ simulation.microstate() };
            auto const& keys{ logical_slot_keys(simulation) };
            auto const site_count{ lattice.sites().size() };

            ut::expect(ut::eq(keys.size(), site_count * Probes::slot_count));
            for (auto const& site : lattice.sites())
            {
                ut::expect(site.max_neighbors() >= 2);
                const std::array<RateClassKey, Probes::slot_count> expected{
                    2, 0, 1, 1, 0, 0, 0, 0,
                    site.index() % 2 == 0 ? 3u : 0u,
                    site.index() % 2 == 1 ? 3u : 0u
                };

                for (SlotId slot{}; slot < expected.size(); ++slot)
                    ut::expect(ut::eq(
                        keys.at(static_cast<std::size_t>(site.index()) * expected.size() + slot),
                        expected[slot])) << "site " << site.index() << ", slot " << slot;
            }

            enable_class_counts(simulation);
            ut::expect(ut::eq(simulation.class_counts().at(0), std::size_t{}));
            ut::expect(ut::eq(simulation.class_counts().at(1), 2 * site_count));
            ut::expect(ut::eq(simulation.class_counts().at(2), site_count));
            ut::expect(ut::eq(simulation.class_counts().at(3), site_count));

            // Type::diffusion = 1 Hz, dissolution = 2 Hz, deposition = 3 Hz.
            // Two diffusion slots plus one of each other type: 7 Hz per site.
            ut::expect(ut::eq(simulation.rate_tree().rate_sum().value(),
                7.0 * static_cast<double>(site_count)));

            constexpr auto block_size{ std::size_t{ 1 } << rate_tree::base_level };
            for (std::size_t index{}; index < site_count; index += block_size)
                ut::expect(ut::eq(
                    simulation.rate_tree().block_rate(static_cast<lattice::Index>(index)).value(),
                    7.0 * static_cast<double>(std::min(block_size, site_count - index))));
        };

        "selection never chooses absent slots and decodes all active processes"_test = [] {
            ProbeSimulation simulation{ make_probe_setup() };
            auto const initial_keys{ logical_slot_keys(simulation) };
            auto const initial_classes{ simulation.kinetics().kinetic_classes() };
            simulation::AnalysisPlan<kmc::Simulation<ProbeModel>> plan;
            auto& selected{ plan.add<SelectedSlots>() };
            plan.add<simulation::limit::Steps>().set_limit(320);
            plan.add<simulation::limit::Rejections>().set_limit(4096);

            ut::expect(simulation.run(plan) == simulation::Status::analysed);
            ut::expect(not plan.get<simulation::limit::Rejections>().stop_requested(simulation));
            ut::expect(ut::eq(simulation.step(), simulation::Step{ 320 }));
            ut::expect(logical_slot_keys(simulation) == initial_keys);
            ut::expect(simulation.kinetics().kinetic_classes() == initial_classes);
            ut::expect(ut::eq(simulation.rejection_fraction().value(), 0.0));

            for (std::size_t key{ 1 }; key < selected.selected.size(); ++key)
                ut::expect(selected.selected[key] > 0) << "event class selected: " << key;
            ut::expect(selected.neighbor_slots[0] > 0);
            ut::expect(selected.neighbor_slots[1] > 0);
            ut::expect(selected.sparse_slots[0] > 0);
            ut::expect(selected.sparse_slots[1] > 0);
        };
    };
}

#include "catalysis/setups/setups.h"
#include "catalysis/parameters.h"
#include "catalysis/analysis/plans.h"
#include "catalysis/schematics/schematics.h"
#include "simulation/limits.h"
#include <boost/ut.hpp>
#include <cmath>
#include <array>
#include <algorithm>
#include <string>
#include <type_traits>
#include <vector>

namespace ut = boost::ut;
using namespace boost::ut::literals;
using namespace physics::unit::literals;

namespace
{
    using namespace study::catalysis;

    static_assert(ZGBModel::geometry_storage == lattice::geometry::Storage::none);
    static_assert(RuO2Model::geometry_storage == lattice::geometry::Storage::basis_indices);
    static_assert(PdOModel::geometry_storage == lattice::geometry::Storage::basis_indices);
    static_assert(ZGBKinetics::classification == kmc::Classification::source);
    static_assert(ZGBSimulation::slot_storage_bytes_per_site == 6);
    static_assert(ReactiveSimulation::slot_storage_bytes_per_site == 8);
    static_assert(ReactiveProcesses::process_count == 5);
    static_assert(RuO2Model::Processes::process_count == 6);
    static_assert(PdOModel::Processes::process_count == 6);
    static_assert(RuO2Simulation::slot_storage_bytes_per_site == 18);
    static_assert(PdOSimulation::slot_storage_bytes_per_site == 52);
    static_assert(RuO2Kinetics::number_keys() == 33);
    static_assert(PdOKinetics::number_keys() == 16385);
    static_assert(LateralKinetics::number_keys() == 7);
    static_assert(ZGBModel::invalidation_hops == 1 and not ZGBModel::uniform_invalidation);
    static_assert(RuO2Model::invalidation_hops == 1 and not RuO2Model::uniform_invalidation);
    static_assert(PdOModel::invalidation_hops == 2 and not PdOModel::uniform_invalidation);
    static_assert(AdsorptionModel::invalidation_hops == 0 and AdsorptionModel::uniform_invalidation);
    static_assert(LateralModel::invalidation_hops == 1 and not LateralModel::uniform_invalidation);
    static_assert(kmc::invalidation_hops<PdOKinetics, process::Adsorption<co>>() == 0);
    static_assert(kmc::invalidation_hops<PdOKinetics, process::Desorption<co>>() == 1);
    static_assert(kmc::invalidation_hops<PdOKinetics, process::DissociativeAdsorption<oxygen, oxygen>>() == 1);
    using COPair = process::SpeciesPair<co, oxygen>;
    using OPair = process::SpeciesPair<oxygen, oxygen>;
    using PackedRemoval = process::AssociativeDesorptionSet<COPair, OPair>;
    static_assert(kmc::transition::IsPairSet<COPair, OPair>);
    static_assert(not kmc::transition::IsPairSet<COPair, COPair>);
    static_assert(not kmc::transition::IsPairSet<COPair, process::SpeciesPair<oxygen, co>>);
    static_assert(kmc::invalidation_hops<PdOKinetics, process::AssociativeDesorption<oxygen, oxygen>>() == 2);
    static_assert(kmc::invalidation_hops<PdOKinetics, PackedRemoval>() == 2);
    static_assert(kmc::invalidation_hops<RuO2Kinetics, PackedRemoval>() == 1);
    static_assert(kmc::partial_invalidation<PdOKinetics, PackedRemoval>());
    static_assert(kmc::partial_invalidation<ZGBKinetics, PackedRemoval>());
    static_assert(PackedRemoval::population_change(co, co, oxygen) == -1);
    static_assert(PackedRemoval::population_change(oxygen, oxygen, oxygen) == -2);
    static_assert(kmc::invalidation_hops<PdOKinetics, process::Diffusion<co, oxygen>>() == 2);

    static_assert(kmc::partial_invalidation<ZGBKinetics, process::DissociativeAdsorption<oxygen, oxygen>>());
    static_assert(kmc::partial_invalidation<RuO2Kinetics, process::Diffusion<co, oxygen>>());
    static_assert(kmc::partial_invalidation<PdOKinetics, process::Diffusion<co, oxygen>>());
    static_assert(not kmc::partial_invalidation<PdOKinetics, process::Desorption<co>>());

    // Conservatively attribute the full dependency radius to the source
    // to exercise the existing complete-record path with identical physics.
    template <class Kinetics_>
    struct FullRecordKinetics : Kinetics_
    {
        explicit FullRecordKinetics(Kinetics_ const& kinetics) : Kinetics_{kinetics} {}

        template <class Process_>
        static constexpr std::size_t rate_source_invalidation_hops{
            kmc::invalidation_hops<Kinetics_, Process_>()};
    };

    template <class Simulation_>
    struct TrackClassCounts final : kmc::Observer<Simulation_>
    {
        bool requires_class_counts(kmc::ProcessId) const override { return true; }
        bool observes_snapshots() const override { return false; }
        std::string_view name() const override { return "track-class-counts"; }
    };

    template <simulation::Policy policy = simulation::Policy::performance, class Model_>
    void check_partial_updates(simulation::Setup<Model_> setup)
    {
        using Kinetics = FullRecordKinetics<typename Model_::Kinetics>;
        using ReferenceModel = kmc::Model<Microstate, Kinetics, typename Model_::Processes>;
        using Reference = kmc::Simulation<ReferenceModel>;
        using Optimized = kmc::Simulation<Model_, policy>;
        static_assert(not ReferenceModel::Processes::template partial_invalidation<Kinetics>);
        setup.seed = simulation::Seed{1,2,3,4,5,6,7,8};
        simulation::Setup<ReferenceModel> reference_setup{
            .name = setup.name,
            .geometry = setup.geometry,
            .initialize = setup.initialize,
            .model = ReferenceModel{Kinetics{setup.model.kinetics()}, setup.model.processes()},
            .seed = setup.seed,
            .initializer_geometry_storage = setup.initializer_geometry_storage
        };
        auto geometry{setup.create_geometry()};
        Reference reference{reference_setup, geometry};
        Optimized optimized{setup, geometry};

        for (simulation::Step target : {simulation::Step{1}, simulation::Step{20},
            simulation::Step{100}, simulation::Step{1000}})
        {
            typename Reference::AnalysisPlan reference_plan;
            typename Optimized::AnalysisPlan optimized_plan;
            if (target != 20)
            {
                reference_plan.template add<TrackClassCounts>();
                optimized_plan.template add<TrackClassCounts>();
            }
            reference_plan.template add<simulation::limit::Steps>().set_limit(target);
            optimized_plan.template add<simulation::limit::Steps>().set_limit(target);
            reference.run(reference_plan);
            optimized.run(optimized_plan);
            ut::expect(reference.step() == target and optimized.step() == target);
            ut::expect(reference.time() == optimized.time());
            ut::expect(reference.rng().state() == optimized.rng().state());
            ut::expect(reference.rate_tree().rate_sum() == optimized.rate_tree().rate_sum());
            ut::expect(reference.class_counts() == optimized.class_counts());
            ut::expect(optimized.class_counts_enabled() == (target != 20));
            std::vector<std::size_t> populations(optimized.class_counts().size());
            for (auto site : optimized.microstate().sites())
            {
                const auto index{site.index()};
                ut::expect(reference.microstate().species(index) == site.species());
                ut::expect(reference.source_eligible(index) == optimized.source_eligible(index));
                ut::expect(not optimized.site_update_queued(index));
                ut::expect(not optimized.block_update_queued(index));
                for (kmc::SlotId slot{}; slot < Model_::slots_per_site; ++slot)
                {
                    const auto key{optimized.slot_class_key(index, slot)};
                    ut::expect(reference.slot_class_key(index, slot) == key);
                    if (key != kmc::RateClassKey{}) ++populations[key];
                }
            }
            if (optimized.class_counts_enabled())
                ut::expect(optimized.class_counts() == populations);
        }
    }

    template <class Simulation_>
    void check_benchmark(simulation::Setup<typename Simulation_::Model> setup, std::size_t degree,
        std::size_t sites)
    {
        setup.seed = simulation::Seed{1,2,3,4,5,6,7,8};
        simulation::AnalysisPlan<Simulation_> plan;
        auto& coverage{plan.template add<analysis::Coverage>()};
        plan.template add<simulation::limit::Steps>().set_limit(1000);
        ut::expect(plan.geometry_storage() == lattice::geometry::Storage::none);
        setup.prepare_geometry(plan);
        ut::expect((setup.required_geometry_storage() & lattice::geometry::Storage::positions) == lattice::geometry::Storage::none);
        constexpr bool basis_required{(Simulation_::Model::geometry_storage & lattice::geometry::Storage::basis_indices) != lattice::geometry::Storage::none};
        ut::expect(((setup.required_geometry_storage() & lattice::geometry::Storage::basis_indices) != lattice::geometry::Storage::none) == basis_required);
        Simulation_ sim{setup};
        auto const& state{sim.microstate()};
        ut::expect(state.geometry().stored_position_count() == 0u);
        ut::expect(not state.geometry().has_positions());
        ut::expect(state.geometry().has_basis_indices() == basis_required);
        ut::expect(state.geometry().stored_basis_count() == (basis_required ? state.size() : 0u));
        ut::expect(state.size() == sites);
        for (auto site : state.sites()) ut::expect(site.max_neighbors() == degree);
        sim.run(plan);
        ut::expect(sim.step() == 1000u);
        ut::expect(sim.rejections() == 0u);
        ut::expect(coverage.adsorbed() + coverage.count(process::Category::dissociative_adsorption, co) - coverage.desorbed() - coverage.produced() == state.count(co));
        ut::expect(2 * (coverage.count(process::Category::dissociative_adsorption, oxygen) - coverage.count(process::Category::associative_desorption, oxygen))
            + coverage.count(process::Category::dissociative_adsorption, co) - coverage.produced() == state.count(oxygen));
        ut::expect(sim.time().value() > 0.);
        simulation::Step events{};
        for (auto category : magic_enum::enum_values<process::Category>())
            for (auto species : {co, oxygen}) events += coverage.count(category, species);
        ut::expect(events == sim.step());

        double expected{};
        for (auto site : state.sites())
            sim.model().processes().for_each([&](auto const& reaction, kmc::SlotId offset, kmc::ProcessId) {
                for (kmc::SlotId slot{}; slot < std::remove_cvref_t<decltype(reaction)>::slot_count; ++slot)
                {
                    kmc::RateClassKey key{};
                    if (reaction.is_candidate(site) and kmc::has_slot(reaction, site, slot))
                    {
                        const auto location{kmc::slot_location<std::remove_cvref_t<decltype(reaction)>>(
                             state.geometry().neighbors(site.index()), slot)};
                        if (kmc::is_location_candidate(reaction, location, state))
                        {
                            const auto descriptor{sim.kinetics().classify(reaction, location, state)};
                            key = sim.kinetics().key(descriptor);
                            expected += sim.kinetics().rate(descriptor).value();
                        }
                    }
                    ut::expect(sim.slot_class_key(site.index(), offset + slot) == key);
                }
            });
        const auto actual{sim.rate_tree().rate_sum().value()};
        ut::expect(std::abs(actual - expected) <= 1e-12 * expected);
    }

    ut::suite<"catalysis.model"> tests = [] {
        "partial neighbor updates preserve full-record trajectories"_test = [] {
            check_partial_updates(setup::zgb(.45, 12));
            check_partial_updates<simulation::Policy::memory>(setup::zgb(.45, 12));
            check_partial_updates(setup::ruo2(rate_law::oxide_reference<false>, 8));
            check_partial_updates<simulation::Policy::memory>(setup::ruo2(rate_law::oxide_reference<false>, 8));
            check_partial_updates(setup::pdo(rate_law::pdo, 8));
            check_partial_updates<simulation::Policy::memory>(setup::pdo(rate_law::pdo, 8));
        };

        "ZGB normalized impingement and finite-rate benchmark"_test = [] {
            const ZGBKinetics kinetics{.45};
            ut::expect(kinetics.rate({process::Category::adsorption, co}) == .45_Hz);
            ut::expect(std::abs(kinetics.rate({process::Category::dissociative_adsorption, oxygen}).value() - .275) < 1e-14);
            ut::expect(kinetics.rate({process::Category::associative_desorption, co}) == 1.e15_Hz);
            ut::expect(kinetics.rate({process::Category::desorption, co}) == 1.e-13_Hz);
            check_benchmark<ZGBSimulation>(setup::zgb(.45, 12), 4, 144);
        };

        "packed pair removal preserves orientation, reaction keys and occupations"_test = [] {
            const auto setup{setup::pdo(rate_law::pdo, 8)};
            simulation::RNG rng{simulation::Seed{1,2,3,4,5,6,7,8}};
            auto state{setup.create_microstate(rng)};
            state.fill(oxygen);
            const lattice::Index low{};
            const auto high{state.geometry().neighbors(low)[0]};
            const kmc::event::Location forward{low, high}, reverse{high, low};
            const PdOKinetics pd;
            const RuO2Kinetics ru;
            const Kinetics basic;
            const PackedRemoval packed;
            const process::AssociativeDesorption<oxygen, oxygen> oxygen_pair;
            const process::AssociativeDesorption<co, oxygen> mixed_pair;

            ut::expect(packed.is_candidate(state.site(low)));
            ut::expect(packed.is_candidate(forward, state));
            ut::expect(not packed.is_candidate(reverse, state));
            ut::expect(basic.classify(packed, state.site(low)) == kinetics::Descriptor{process::Category::associative_desorption, oxygen});
            ut::expect(pd.key(pd.classify(packed, forward, state)) ==
                pd.key(pd.classify(oxygen_pair, forward, state)));
            ut::expect(ru.key(ru.classify(packed, forward, state)) ==
                ru.key(ru.classify(oxygen_pair, forward, state)));

            state.set_occupation(high, co);
            ut::expect(not packed.is_candidate(forward, state));
            ut::expect(packed.is_candidate(reverse, state));
            ut::expect(basic.classify(packed, state.site(high)) == kinetics::Descriptor{process::Category::associative_desorption, co});
            ut::expect(pd.key(pd.classify(packed, reverse, state)) ==
                pd.key(pd.classify(mixed_pair, reverse, state)));
            ut::expect(ru.key(ru.classify(packed, reverse, state)) ==
                ru.key(ru.classify(mixed_pair, reverse, state)));

            const std::array endpoints{state.geometry().neighbors(high), state.geometry().neighbors(low)};
            packed.execute(endpoints, state);
            ut::expect(state.occupation(high) == vacant and state.occupation(low) == vacant);
            ut::expect(not packed.is_candidate(state.site(high)));
        };

        "packed diffusion retains species-specific kinetic keys"_test = [] {
            using Packed = process::Diffusion<co, oxygen>;
            using AnyMove = process::Diffusion<>;
            auto setup{setup::pdo(rate_law::pdo, 8)};
            simulation::RNG rng{simulation::Seed{1,2,3,4,5,6,7,8}};
            auto state{setup.create_microstate(rng)};
            state.fill(vacant);
            const lattice::Index source{};
            const auto target{state.geometry().neighbors(source)[0]};
            const kmc::event::Location location{source, target};
            const std::array endpoints{state.geometry().neighbors(source), state.geometry().neighbors(target)};
            const auto settings{ReactiveProcesses{}.settings(state)};
            ut::expect(settings.find("[adsorption]\n* -> CO") != std::string::npos);
            ut::expect(settings.find("[dissociative_adsorption]\n* + * -> O + O") != std::string::npos);
            ut::expect(settings.find("[associative_desorption]\nCO + O -> * + *\nO + O -> * + *") != std::string::npos);
            ut::expect(settings.find("[desorption]\nCO -> *") != std::string::npos);
            ut::expect(settings.find("[diffusion]\nCO + * -> * + CO\nO + * -> * + O") != std::string::npos);
            ut::expect(not AnyMove{}.is_candidate(state.site(source)));
            const PdOKinetics pd;
            const RuO2Kinetics ru;
            const Kinetics basic;
            for (auto species : {co, oxygen})
            {
                state.set_occupation(source, species);
                const auto expected{ kinetics::Descriptor{process::Category::diffusion, species} };
                ut::expect(Packed{}.is_candidate(state.site(source)));
                ut::expect(Packed{}.is_candidate(location, state));
                ut::expect(AnyMove{}.is_candidate(state.site(source)));
                ut::expect(AnyMove{}.is_candidate(location, state));
                ut::expect(basic.classify(Packed{}, state.site(source)) == expected);
                ut::expect(basic.classify(AnyMove{}, state.site(source)) == expected);
                const auto descriptor{ pd.classify(Packed{}, location, state) };
                const auto ru_descriptor{ ru.classify(Packed{}, location, state) };
                ut::expect(descriptor.category == expected.category and descriptor.species == expected.species);
                ut::expect(ru_descriptor.category == expected.category and ru_descriptor.species == expected.species);
                ut::expect(pd.descriptor(pd.key(descriptor)).category == expected.category and pd.descriptor(pd.key(descriptor)).species == expected.species);
                ut::expect(ru.descriptor(ru.key(ru_descriptor)).category == expected.category and ru.descriptor(ru.key(ru_descriptor)).species == expected.species);
                if (species == co)
                {
                    ut::expect(pd.key(descriptor) == pd.key(pd.classify(process::Diffusion<co>{}, location, state)));
                    ut::expect(ru.key(ru_descriptor) == ru.key(ru.classify(process::Diffusion<co>{}, location, state)));
                }
                else
                {
                    ut::expect(pd.key(descriptor) == pd.key(pd.classify(process::Diffusion<oxygen>{}, location, state)));
                    ut::expect(ru.key(ru_descriptor) == ru.key(ru.classify(process::Diffusion<oxygen>{}, location, state)));
                }
                AnyMove{}.execute(endpoints, state);
                ut::expect(state.occupation(source) == vacant);
                ut::expect(state.occupation(target) == species);
                ut::expect(not AnyMove{}.is_candidate(location, state));
                state.set_occupation(target, vacant);
            }
        };

        "RuO2 and PdO basis-dependent rates and topology"_test = [] {
            const RuO2Kinetics ru;
            const PdOKinetics pd;
            ut::expect(ru.rate({process::Category::desorption, co, 0, 0, 0}) < ru.rate({process::Category::desorption, co, 1, 1, 0}));
            ut::expect(ru.rate({process::Category::associative_desorption, co, 0, 1, 0}) > ru.rate({process::Category::associative_desorption, co, 0, 0, 0}));
            ut::expect(pd.rate({process::Category::dissociative_adsorption, oxygen, 0, 0, 0}) < pd.rate({process::Category::dissociative_adsorption, oxygen, 0, 1, 0}));
            ut::expect(pd.rate({process::Category::desorption, co, 0, 0, 28}) > pd.rate({process::Category::desorption, co, 0, 0, 0}));
            const auto d{pd.descriptor(pd.key({process::Category::diffusion, oxygen, 1, 0, -28}))};
            ut::expect(d.category == process::Category::diffusion and d.species == oxygen);
            ut::expect(d.first == 1u and d.second == 0u and d.correction == -28);
            check_benchmark<RuO2Simulation>(setup::ruo2(rate_law::oxide_reference<false>, 8), 4, 128);
            check_benchmark<PdOSimulation>(setup::pdo(rate_law::pdo, 8), 6, 128);
        };

        "PdO interaction table preserves ordered pair energies"_test = [] {
            constexpr std::array co_co{8, 14, 14, 13};
            constexpr std::array o_o{8, 8, 8, 7};
            constexpr std::array o_co{6, 13, 12, 11};
            for (auto a : {vacant, co, oxygen})
                for (auto b : {vacant, co, oxygen})
                    for (std::size_t i{}; i < 2; ++i)
                        for (std::size_t j{}; j < 2; ++j)
                        {
                            int expected{};
                            if (a != vacant and b != vacant)
                                expected = a == b ? 2 * (a == co ? co_co : o_o)[2 * i + j]
                                    : 2 * o_co[a == co ? 2 * j + i : 2 * i + j];
                            ut::expect(PdOKinetics::interaction(a, i, b, j) == expected);
                            ut::expect(RuO2Kinetics::interaction(a, i, b, j) == 0);
                        }
        };

        "PdO correction catalogue includes highly occupied oxygen pairs"_test = [] {
            const auto setup{setup::pdo(rate_law::pdo, 8)};
            simulation::RNG rng{simulation::Seed{1,2,3,4,5,6,7,8}};
            auto state{setup.create_microstate(rng)};
            auto const& geometry{state.geometry()};
            for (auto site : state.sites())
                state.set_species(site.index(), site.basis_index() == 0 ? oxygen : co);

            const auto source{lattice::Index{0}};
            ut::expect(geometry.basis_index(source) == 0u);
            const auto neighbors{geometry.neighbors(source)};
            const auto target{std::ranges::find_if(neighbors,
                [&](auto index) { return geometry.basis_index(index) == 0u; })};
            ut::expect(target != neighbors.end());
            if (target == neighbors.end()) return;

            const PdOKinetics kinetics;
            const auto d{kinetics.classify(process::AssociativeDesorption<oxygen, oxygen>{},
                kmc::event::Location{source, *target}, state)};
            ut::expect(d.category == process::Category::associative_desorption and d.species == oxygen);
            ut::expect(d.correction == 256);
            const auto reversed{kinetics.classify(process::AssociativeDesorption<oxygen, oxygen>{},
                kmc::event::Location{*target, source}, state)};
            ut::expect(kinetics.key(reversed) == kinetics.key(d));
            const auto decoded{kinetics.descriptor(kinetics.key(d))};
            ut::expect(decoded.first == d.first and decoded.second == d.second and decoded.correction == d.correction);
            ut::expect(kinetics.rate(d).value() > 0.);

            for (int correction : {-140, 0, 256, 308})
            {
                const auto key{kinetics.key({process::Category::associative_desorption, oxygen, 0, 0, correction})};
                ut::expect(key < PdOKinetics::number_keys());
                ut::expect(kinetics.descriptor(key).correction == correction);
            }
            ut::expect(ut::throws<std::invalid_argument>([&] {
                (void)kinetics.key({process::Category::associative_desorption, oxygen, 0, 0, -PdOKinetics::offset - 1});
            }));
            ut::expect(ut::throws<std::invalid_argument>([&] {
                (void)kinetics.key({process::Category::associative_desorption, oxygen, 0, 0, PdOKinetics::stride - PdOKinetics::offset});
            }));
        };

        "parameter aggregates are independent of benchmark presets"_test = [] {
            static_assert(Kinetics::Parameters{}.co_adsorption == kmc::Rate{});
            static_assert(AdsorptionKinetics::Parameters{}.delta_g == physics::quantity::Energy{});
            static_assert(RuO2Kinetics::Parameters{}.co_pressure == physics::quantity::Pressure{});
            static_assert(rate_law::oxidation.co_adsorption == 1_Hz);
            static_assert(rate_law::reactive.co_adsorption == rate_law::oxidation.co_adsorption);
            static_assert(rate_law::reactive.oxidation == rate_law::oxidation.oxidation);
            static_assert(std::derived_from<LateralKinetics::Parameters, AdsorptionKinetics::Parameters>);
            static_assert(rate_law::lateral.delta_g == rate_law::adsorption.delta_g);
            static_assert(rate_law::lateral.interaction == 0.15_eV);
            LateralKinetics lateral;
            auto parameters{rate_law::lateral};
            parameters.interaction = 0.2_eV;
            parameters.delta_g = -0.4_eV;
            lateral.set(parameters);
            ut::expect(lateral.interaction() == 0.2_eV);
            ut::expect(lateral.delta_g() == -0.4_eV);
            static_assert(rate_law::adsorption.delta_g == -0.5_eV);
            static_assert(rate_law::ruo2.temperature == 450_K);
            static_assert(rate_law::pdo.temperature == 600_K);
            RuO2Kinetics oxide{rate_law::ruo2};
            oxide.set_temperature(600_K);
            const RuO2Kinetics reference{rate_law::oxide_reference<false>};
            ut::expect(oxide.temperature() == reference.temperature());
            ut::expect(oxide.rate({process::Category::adsorption, co, 0, 0, 0}) ==
                reference.rate({process::Category::adsorption, co, 0, 0, 0}));
            const Kinetics inactive{Kinetics::Parameters{}};
            ut::expect(inactive.rate({process::Category::adsorption, co}) == kmc::Rate{});
        };

        "tutorial rate laws and independent-site equilibrium"_test = [] {
            const AdsorptionKinetics kinetics;
            const double expected_ads{1.e5 * 3.5e-10 * 3.5e-10 /
                std::sqrt(2. * 3.141592653589793 * 28.0101 * 1.66053906892e-27 * 1.380649e-23 * 600.)};
            const double ratio{std::exp(-0.5 * 1.602176634e-19 / (1.380649e-23 * 600.))};
            ut::expect(std::abs(kinetics.adsorption_rate().value() / expected_ads - 1.) < 1e-12);
            ut::expect(std::abs(kinetics.desorption_rate().value() / (expected_ads * ratio) - 1.) < 1e-12);
            ut::expect(std::abs(kinetics.equilibrium_coverage().value() - 1. / (1. + ratio)) < 1e-12);
            auto parameters{rate_law::adsorption};
            parameters.delta_g = 0_eV;
            const AdsorptionKinetics symmetric{parameters};
            ut::expect(symmetric.adsorption_rate() == symmetric.desorption_rate());
            ut::expect(symmetric.equilibrium_coverage() == 0.5);
            parameters = rate_law::adsorption;
            parameters.pressure = 0_bar;
            const AdsorptionKinetics zero_pressure{parameters};
            ut::expect(zero_pressure.adsorption_rate() == 0_Hz);
            ut::expect(zero_pressure.desorption_rate() == 0_Hz);
        };

        "reversible CO occupation and event-count coverage"_test = [] {
            auto parameters{rate_law::adsorption};
            parameters.delta_g = 0_eV;
            auto setup{setup::adsorption(AdsorptionKinetics{parameters}, 8)};
            setup.seed = simulation::Seed{1,2,3,4,5,6,7,8};
            AdsorptionSimulation sim{setup};
            auto const& state{sim.microstate()};
            ut::expect(state.size() == std::size_t{64});
            ut::expect(state.count(vacant) == state.size());
            ut::expect(state.species_table().size() == std::size_t{1});
            for (auto site : state.sites())
                ut::expect(site.max_neighbors() == std::size_t{4});
            const auto expected{state.size() * sim.kinetics().adsorption_rate()};
            ut::expect(std::abs(sim.rate_tree().rate_sum().value() / expected.value() - 1.) < 1e-12);
            AdsorptionPlan plan;
            auto& coverage{plan.add<analysis::Coverage>()};
            plan.add<simulation::limit::Steps>().set_limit(1000);
            sim.run(plan);
            ut::expect(sim.step() == 1000u);
            ut::expect(sim.rejections() == 0u);
            ut::expect(coverage.adsorbed() + coverage.desorbed() == sim.step());
            ut::expect(coverage.adsorbed() - coverage.desorbed() == state.count(co));
            ut::expect(std::abs(coverage.co_fraction() - state.fraction(co).value()) < 1e-12);
            ut::expect(std::abs(coverage.vacancy_fraction() - state.fraction(vacant).value()) < 1e-12);
            ut::expect(std::abs(sim.rate_tree().rate_sum().value() / expected.value() - 1.) < 1e-12);
            ut::expect(sim.time().value() > 0.);
            const auto expected_activity{static_cast<double>(coverage.adsorbed()) /
                (6.02214076e23 * sim.time().value())};
            ut::expect(std::abs(coverage.activity_rate(coverage.adsorbed()).value() / expected_activity - 1.) < 1e-12);
            simulation::Observables observations;
            coverage.describe(observations);
            ut::expect(observations.plots.size() == std::size_t{2});
            ut::expect(observations.plots[0].log_x and observations.plots[1].log_x);
            ut::expect(observations.plots[1].y_unit == "fkat");
            ut::expect(std::abs(observations.plots[1].curves[0].y[0] * 1e-15 / expected_activity - 1.) < 1e-12);
        };

        "lateral interaction classes and local rate updates"_test = [] {
            auto parameters{rate_law::adsorption};
            parameters.delta_g = -0.3_eV;
            auto setup{setup::lateral(LateralKinetics{LateralKinetics::Parameters{parameters, 0.1_eV}}, 8)};
            setup.seed = simulation::Seed{1,2,3,4,5,6,7,8};
            LateralSimulation sim{setup};
            auto const& kinetics{sim.kinetics()};
            for (std::uint8_t n{}; n <= 4; ++n)
            {
                const LateralKinetics::Descriptor descriptor{process::Category::desorption, co, n};
                const auto decoded{kinetics.descriptor(kinetics.key(descriptor))};
                ut::expect(decoded.category == process::Category::desorption and decoded.species == co);
                ut::expect(decoded.neighbors == n);
                const double expected{kinetics.adsorption_rate().value() *
                    std::exp((-0.3 + 0.1 * n) * 1.602176634e-19 / (1.380649e-23 * 600.))};
                ut::expect(std::abs(kinetics.rate(descriptor).value() / expected - 1.) < 1e-12);
            }
            LateralPlan plan;
            auto& coverage{plan.add<analysis::Coverage>()};
            plan.add<simulation::limit::Steps>().set_limit(2000);
            sim.run(plan);
            auto const& state{sim.microstate()};
            double total{};
            for (auto site : state.sites())
            {
                std::uint8_t neighbors{};
                for (auto neighbor : state.neighbors(site.index()))
                    if (neighbor.species() == co) ++neighbors;
                const auto descriptor{site.is_vacant() ?
                    LateralKinetics::Descriptor{process::Category::adsorption, co, 0} :
                    LateralKinetics::Descriptor{process::Category::desorption, co, neighbors}};
                const auto slot{site.is_vacant() ? kmc::SlotId{0} : kmc::SlotId{1}};
                ut::expect(sim.slot_class_key(site.index(), slot) == kinetics.key(descriptor));
                total += kinetics.rate(descriptor).value();
            }
            ut::expect(sim.step() == 2000u);
            ut::expect(sim.rejections() == 0u);
            ut::expect(std::abs(sim.rate_tree().rate_sum().value() / total - 1.) < 1e-12);
            ut::expect(coverage.adsorbed() - coverage.desorbed() == state.count(co));
        };

        "reversible oxidation and diffusion conserve species balance"_test = [] {
            auto setup{setup::reactive(Kinetics{Kinetics::Parameters{
                .co_adsorption = 1_Hz, .oxygen_adsorption = 1_Hz, .oxidation = 10_Hz,
                .co_desorption = 1_Hz, .oxygen_desorption = 1_Hz,
                .co_diffusion = 5_Hz, .oxygen_diffusion = 5_Hz}},
                setup::square(2400_pm, 400_pm))};
            setup.seed = simulation::Seed{1,2,3,4,5,6,7,8};
            ReactiveSimulation sim{setup};
            ReactivePlan plan;
            auto& coverage{plan.add<analysis::Coverage>()};
            plan.add<simulation::limit::Steps>().set_limit(5000);
            sim.run(plan);
            auto const& state{sim.microstate()};
            ut::expect(sim.step() == 5000u);
            ut::expect(sim.rejections() == 0u);
            ut::expect(coverage.produced() > 0u);
            ut::expect(coverage.count(process::Category::diffusion, co) > 0u);
            ut::expect(coverage.count(process::Category::diffusion, oxygen) > 0u);
            ut::expect(coverage.desorbed() > 0u);
            ut::expect(coverage.count(process::Category::associative_desorption, oxygen) > 0u);
            ut::expect(coverage.adsorbed() - coverage.desorbed() - coverage.produced() == state.count(co));
            ut::expect(2 * (coverage.count(process::Category::dissociative_adsorption, oxygen) - coverage.count(process::Category::associative_desorption, oxygen))
                - coverage.produced() == state.count(oxygen));
            simulation::Step events{};
            for (auto category : magic_enum::enum_values<process::Category>())
            for (auto species : {co, oxygen}) events += coverage.count(category, species);
            ut::expect(events == sim.step());

            // Independently enumerate eligible physical events, including periodic pairs.
            double total{};
            for (auto site : state.sites())
            {
                if (site.is_vacant()) total += sim.kinetics().rate({process::Category::adsorption, co}).value();
                if (site.species() == co) total += sim.kinetics().rate({process::Category::desorption, co}).value();
                for (auto neighbor : state.neighbors(site.index()))
                {
                    if (site.is_vacant() and neighbor.is_vacant() and site.index() < neighbor.index())
                        total += sim.kinetics().rate({process::Category::dissociative_adsorption, oxygen}).value();
                    if (site.species() == oxygen and neighbor.species() == oxygen and site.index() < neighbor.index())
                        total += sim.kinetics().rate({process::Category::associative_desorption, oxygen}).value();
                    if (site.species() == co and neighbor.species() == oxygen)
                        total += sim.kinetics().rate({process::Category::associative_desorption, co}).value();
                    if (site.species() == co and neighbor.is_vacant())
                        total += sim.kinetics().rate({process::Category::diffusion, co}).value();
                    if (site.species() == oxygen and neighbor.is_vacant())
                        total += sim.kinetics().rate({process::Category::diffusion, oxygen}).value();
                }
            }
            ut::expect(std::abs(sim.rate_tree().rate_sum().value() / total - 1.) < 1e-12);
        };

        "square surface and vacant pair rates"_test = [] {
            auto setup{setup::oxidation(Kinetics{Kinetics::Parameters{.co_adsorption = 2_Hz, .oxygen_adsorption = 3_Hz, .oxidation = 10_Hz}}, setup::square(2400_pm, 400_pm))};
            Simulation simulation{setup};
            auto const& state{simulation.microstate()};
            ut::expect(state.size() == std::size_t{36});
            for (auto site : state.sites())
                ut::expect(site.max_neighbors() == std::size_t{4});
            // One CO slot per site and two undirected O2 pairs per site.
            ut::expect(simulation.rate_tree().rate_sum() == state.size() * 8_Hz);
            auto plan{analysis::plan::basic({})};
            plan.add<simulation::limit::Steps>().set_limit(100);
            simulation.run(plan);
            ut::expect(simulation.step() > 0u);
            ut::expect(simulation.rejections() == 0u);
            ut::expect(state.count(co) + state.count(oxygen) + state.count(vacant) == state.size());
        };

        "elementary events change the intended sites"_test = [] {
            auto setup{setup::oxidation()};
            simulation::RNG rng;
            auto state{setup.create_microstate(rng)};
            auto const source{state.site(0)};
            auto const target{state.geometry().neighbors(0).front()};
            const kmc::event::Location pair{source.index(), target};
            process::DissociativeAdsorption<oxygen, oxygen> adsorption;
            ut::expect(adsorption.is_candidate(source));
            ut::expect(adsorption.is_candidate(pair, state));
            ut::expect(not adsorption.is_candidate(kmc::event::Location{target, source.index()}, state));
            const std::array endpoints{state.geometry().neighbors(source.index()),
                state.geometry().neighbors(target)};
            adsorption.execute(endpoints, state);
            ut::expect(state.species(source.index()) == oxygen);
            ut::expect(state.species(target) == oxygen);
            state.set_species(source.index(), vacant);
            process::Adsorption<co>{}.execute(std::span{endpoints}.first(1), state);
            ut::expect(state.species(source.index()) == co);
            process::AssociativeDesorption<co, oxygen> oxidation;
            ut::expect(oxidation.is_candidate(source));
            ut::expect(oxidation.is_candidate(pair, state));
            oxidation.execute(endpoints, state);
            ut::expect(state.species(source.index()) == vacant);
            ut::expect(state.species(target) == vacant);
        };

        "schematic contains all predefined species without a simulation"_test = [] {
            auto const state{schematic::species()};
            ut::expect(state.species_table().size() == std::size_t{10});
            for (SpeciesId id{1}; id <= state.species_table().size(); ++id)
                ut::expect(state.count(id) > std::size_t{0});
            ut::expect(state.count(vacant) > std::size_t{0});
        };
    };
}

namespace
{
    using namespace study::catalysis;
    static_assert(std::same_as<kmc::transition::PairInsertion<oxygen, oxygen>,
        kmc::transition::Pair<kmc::transition::Insertion<oxygen>, kmc::transition::Insertion<oxygen>>>);
    static_assert(std::same_as<kmc::transition::PairRemoval<co, oxygen>,
        kmc::transition::Pair<kmc::transition::Removal<co>, kmc::transition::Removal<oxygen>>>);
    static_assert(process::AssociativeDesorption<oxygen, oxygen>::symmetric);
    static_assert(not process::AssociativeDesorption<co, oxygen>::symmetric);
    static_assert(process::AssociativeDesorption<oxygen, oxygen>::category == process::AssociativeDesorption<co, oxygen>::category);
    static_assert(kinetics::classify(process::Adsorption<co>{}, vacant) ==
        kinetics::Descriptor{process::Category::adsorption, co});
    static_assert(kinetics::classify(process::DissociativeAdsorption<oxygen, oxygen>{}, vacant) ==
        kinetics::Descriptor{process::Category::dissociative_adsorption, oxygen});
    static_assert(kinetics::classify(process::DissociativeAdsorption<co, oxygen>{}, vacant) ==
        kinetics::Descriptor{process::Category::dissociative_adsorption, co});
    static_assert(kinetics::classify(PackedRemoval{}, co) ==
        kinetics::Descriptor{process::Category::associative_desorption, co});
    static_assert(kinetics::classify(PackedRemoval{}, oxygen) ==
        kinetics::Descriptor{process::Category::associative_desorption, oxygen});
    static_assert(kinetics::classify(process::Diffusion<co, oxygen>{}, co) ==
        kinetics::Descriptor{process::Category::diffusion, co});
    static_assert(kinetics::classify(process::Diffusion<>{}, oxygen) ==
        kinetics::Descriptor{process::Category::diffusion, oxygen});
    static_assert([] {
        for (auto category : {process::Category::adsorption, process::Category::desorption,
            process::Category::dissociative_adsorption, process::Category::associative_desorption,
            process::Category::diffusion})
            for (SpeciesId species : {co, oxygen})
            {
                if (species == oxygen and (category == process::Category::adsorption or category == process::Category::desorption))
                    continue;
                const kinetics::Descriptor d{category, species};
                if (Kinetics::descriptor(Kinetics::key(d)) != d)
                    return false;
            }
        return true;
    }());
    static_assert(process::DissociativeAdsorption<oxygen, oxygen>::symmetric);
    static_assert(not process::DissociativeAdsorption<co, oxygen>::symmetric);
    static_assert(process::DissociativeAdsorption<oxygen, oxygen>::population_change(oxygen) == 2);
    static_assert(process::AssociativeDesorption<co, oxygen>::population_change(co) == -1);
    static_assert(process::AssociativeDesorption<co, oxygen>::population_change(oxygen) == -1);
    static_assert(process::Diffusion<co, oxygen>::population_change(co) == 0);
    static_assert(process::DissociativeAdsorption<co, oxygen>::population_change(co) == 1);
    static_assert(process::DissociativeAdsorption<co, oxygen>::population_change(oxygen) == 1);
}

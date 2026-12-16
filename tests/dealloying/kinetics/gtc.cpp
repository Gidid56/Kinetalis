#include "simulation/limits.h"
#include <concepts>
#include "dealloying/kinetics/gtc/gtc.h"
#include "dealloying/kinetics/power_law_bond_energy.h"
#include "dealloying/kinetics/gtc/geometry.h"
#include "dealloying/kinetics/gtc/path_cache.h"
#include "dealloying/analysis/descriptor_format.h"
#include "microstate/element/elements.h"
#include "dealloying/model.h"
#include "dealloying/processes.h"
#include "kmc/simulation.h"
#include "simulation/analysis_plan.h"
#include "kmc/observers/grouped_kinetic_activity.h"
#include "kmc/observers/kinetic_activity.h"
#include "physics/equations/kinetics.h"

#include <boost/ut.hpp>
#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <map>
#include <numeric>
#include <ranges>
#include <type_traits>
#include <vector>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <string>

namespace ut = boost::ut;
using namespace boost::ut::literals;
using namespace physics::unit::literals;

namespace
{
    using namespace kmc;
    namespace kinetics = study::dealloying::kinetics;
    using enum chemistry::Element;

    void expect_rate(Rate actual, Rate expected)
    {
        ut::expect(std::abs(actual.value() / expected.value() - 1.0) < 1e-12);
    }


    using Elements = microstate::Elements<>;
    using GtcModel = kmc::Model<Elements, kinetics::gtc::GTC, study::dealloying::Processes>;
    using GtcSimulation = kmc::Simulation<GtcModel>;
    static_assert(GtcSimulation::slot_storage_bytes_per_site == 52);
    static_assert(GtcSimulation::site_rate_cache_bytes_per_site == sizeof(Rate));
    static_assert(kmc::Simulation<study::dealloying::Model>::slot_storage_bytes_per_site == 4);
    static_assert(kmc::Simulation<study::dealloying::Model, simulation::Policy::performance>::site_rate_cache_bytes_per_site == sizeof(Rate));
    static_assert(kmc::Simulation<study::dealloying::Model, simulation::Policy::memory>::site_rate_cache_bytes_per_site == 0);

    simulation::Setup<GtcModel> gtc_setup()
    {
        simulation::Setup<GtcModel> setup;
        setup.seed = simulation::Seed{1,2,3,4,5,6,7,8};
        setup.model.kinetics().set_temperature(300_K).set_potential(0.85_V);
        setup.geometry.emplace(lattice::Specification{
            .unit_cell = lattice::UnitCell::conventional<lattice::Bravais::cF>(400_pm),
            .scale = lattice::Parameters::all(1200_pm),
            .periodic_boundaries = math::Axis::x | math::Axis::y | math::Axis::z });
            setup.initialize = [](lattice::SharedGeometry geometry, simulation::RNG&) {
                Elements crystal{ std::move(geometry) };
                crystal.fill(Au);
                for (auto site : crystal.sites())
                if (site.index()%7==0)
                crystal.set_element(site.index(), none);
                else if (site.index()%3==1)
                crystal.set_element(site.index(), Ag);
                return crystal;
            };
            return setup;
            }
            // Rebuild every event from current site occupancy, independently of the
            // cached slot key and incrementally updated site/block sums.
            void expect_gtc_reference_state(GtcSimulation const& simulation)
            {
            auto const& lattice{simulation.microstate()};
            auto const& model{simulation.model()};
            auto const& kinetics{model.kinetics()};
            auto const& classes{kinetics.kinetic_classes()};
            auto const& processes{model.processes()};
            constexpr std::size_t block_size{std::size_t{1}<<kmc::rate_tree::base_level};
            std::vector<Rate> blocks((lattice.sites().size()+block_size-1)/block_size);
            std::vector<std::size_t> counts(classes.size());
            for (auto site:lattice.sites())
            {
            Rate site_total{};
            bool candidate{};
            processes.for_each([&](auto const& process,std::size_t offset, ProcessId) {
            using ProcessT = std::remove_cvref_t<decltype(process)>;
            const bool eligible{process.is_candidate(site)};
            candidate |= eligible;
            Rate process_total{};
            for (std::size_t slot{};slot<ProcessT::slot_count;++slot)
            {
            const auto stored{simulation.slot_class_key(site.index(),offset+slot)};
            kmc::RateClassKey expected{};
            if (eligible and kmc::has_slot(process,site,slot))
            {
            auto location{kmc::slot_location<ProcessT>(lattice.geometry().neighbors(site.index()),slot)};
            if (kmc::is_location_candidate(process,location,lattice))
            {
            const auto descriptor{
            kinetics.classify(process,location,lattice)};
            expected=stored;
            ut::expect(expected != kmc::RateClassKey{})
            << "nonzero GTC class for eligible slot";
            if (expected != kmc::RateClassKey{} and expected < classes.size())
            {
            ut::expect(kinetics.descriptor(expected)==descriptor)
            << "cached GTC descriptor, step " << simulation.step();
            const auto actual_rate{kinetics.rate(descriptor)};
            ut::expect(classes[expected].is_initialized());
            ut::expect(ut::eq(classes[expected].rate.value(),
            actual_rate.value())) << "cached GTC rate";
            ++counts[expected];
            process_total += actual_rate;
            }
            }
            }
            ut::expect(ut::eq(stored,expected))
            << "slot key, step " << simulation.step();
            }
            site_total += process_total;
        });
            blocks[site.index()/block_size] += site_total;
            ut::expect(simulation.source_eligible(site.index())==candidate)
                << "source eligibility, step " << simulation.step();
            ut::expect(not simulation.site_update_queued(site.index()));
            ut::expect(not simulation.block_update_queued(site.index()));
        }

        ut::expect(simulation.class_counts()==counts)
            << "all GTC class populations after step " << simulation.step();
        for (std::size_t i{};i<blocks.size();++i)
            ut::expect(ut::eq(simulation.rate_tree().block_rate(
                static_cast<lattice::Index>(i*block_size)).value(),blocks[i].value()))
                << "incremental block rate after step " << simulation.step();

        std::vector<Rate> levels(std::bit_ceil(blocks.size()));
        std::ranges::copy(blocks,levels.begin());
        for (auto count{levels.size()};count>1;count/=2)
            for (std::size_t i{};i<count/2;++i)
                levels[i]=levels[2*i]+levels[2*i+1];
        ut::expect(ut::eq(simulation.rate_tree().rate_sum().value(),levels.front().value()))
            << "full GTC rate-tree reconstruction after step " << simulation.step();
    }

    class GtcReferenceObserver : public simulation::Observer<GtcSimulation>, public kmc::EventObserver
    {
    public:
        auto& set_target(simulation::Step target)
        {
            target_ = target;
            return *this;
        }

        std::string_view name() const override { return "gtc-full-reference"; }
        bool requires_class_counts(kmc::ProcessId) const override { return true; }
        bool observes_stopping() const override { return true; }
        bool stop_requested(GtcSimulation const& simulation) const override
        {
            return simulation.step()>=target_;
        }
        void initialize(GtcSimulation const& simulation) override
        {
            expect_gtc_reference_state(simulation);
        }
        void snapshot(GtcSimulation const& simulation) override
        {
            expect_gtc_reference_state(simulation);
        }
    private:
        simulation::Step target_{};
    };

    ut::suite<"kinetics.gtc"> gtc_tests = [] {
        "GTC path inspection uses canonical endpoints and the direct fallback"_test = [] {
            auto const paths{kinetics::gtc::candidate_paths(0)};
            ut::expect(paths.size() == 1u);
            if (paths.size() != 1) return;
            auto const& path{paths.front()};
            ut::expect(path.size() == 3u);
            if (path.size() != 3) return;
            ut::expect(bool(path[0] == std::array<double,3>{0.,0.,0.}));
            ut::expect(bool(path[1] == std::array<double,3>{.5,.5,0.}));
            ut::expect(bool(path[2] == std::array<double,3>{1.,1.,0.}));
        };

        "GTC process paths map to the actual periodic hop"_test = [] {
            GtcSimulation sim{gtc_setup()};
            auto const& crystal{sim.microstate()};
            auto const& diffusion{sim.model().processes().get<study::dealloying::process::Diffusion<>>()};
            std::size_t checked{};
            for (auto source : crystal.sites())
            {
                if (not source.is_occupied()) continue;
                for (auto target : crystal.geometry().neighbors(source.index()))
                {
                    if (not crystal.site(target).is_vacant()) continue;
                    auto const location{event::Location{source.index(), target}};
                    auto const paths{diffusion.transition_paths(location, crystal, sim.kinetics())};
                    ut::expect(not paths.empty());
                    auto const expected{source.position() + crystal.geometry().displacement(source.index(), target)};
                    for (auto const& path : paths)
                    {
                        ut::expect(path.size() >= 2u);
                        if (path.size() < 2) continue;
                        ut::expect((path.front() - source.position()).norm() < 0.001_pm);
                        ut::expect((path.back() - expected).norm() < 0.001_pm);
                    }
                    ++checked;
                }
            }
            ut::expect(checked > 0u);
        };

        "dissolution retains power-law rates and an empty environment uses a direct midpoint"_test = [] {
            kinetics::gtc::GTC model;
            kinetics::PowerLawBondEnergy baseline;
            static_assert(kinetics::gtc::GTC::invalidation_hops == 2);
            static_assert(std::derived_from<kinetics::gtc::GTC, kinetics::ElectrochemicalInterface>);
            static_assert(not std::derived_from<kinetics::gtc::GTC, kinetics::PowerLawBondEnergy>);
            model.set_temperature(300_K).set_potential(0.85_V);
            baseline.set_temperature(300_K).set_potential(0.85_V);
            for (auto element : { Ag, Au })
                for (auto n : { study::dealloying::Coordination{3}, study::dealloying::Coordination{6}, study::dealloying::Coordination{9} })
                {
                    expect_rate(model.rate({ study::dealloying::Event::dissolution, element, n, std::nullopt }),
                        baseline.rate({ study::dealloying::Event::dissolution, element, n }));
                    // With no occupied spectator, neither a support arc nor
                    // final-site bonding is available: n_TS=0, not the n=2
                    // PowerLaw fallback.
                    ut::expect(model.rate({ study::dealloying::Event::diffusion, element, n, std::nullopt }) <
                        baseline.rate({ study::dealloying::Event::diffusion, element, n }));
                }
            ut::expect(model.settings().find("direct hop") != std::string::npos);
        };

        "an explicitly specified saddle changes the diffusion rate only"_test = [] {
            kinetics::gtc::GTC model;
            model.set_temperature(300_K).set_potential(0.85_V);
            kinetics::gtc::GTC::Descriptor baseline{ study::dealloying::Event::diffusion, Au, 6, 2.0,
                kinetics::gtc::FccEnvironment::full_mask };
            auto refined{baseline};
            refined.transition_state_coordination = 3.1;
            ut::expect(model.rate(refined) > model.rate(baseline));
            ut::expect(model.key(refined) != model.key(baseline));
            ut::expect(model.number_keys() == std::size_t{3});
            ut::expect(model.descriptor(model.key(refined)) == refined);
            ut::expect(kmc::observer::DescriptorFormat<kinetics::gtc::GTC::Descriptor>::row(refined).find(
                "nTS=3.1") != std::string::npos);

            kinetics::PowerLawBondEnergy reference;
            reference.set_temperature(model.temperature()).set_potential(model.potential());
            expect_rate(model.rate({ study::dealloying::Event::dissolution, Ag, 9, std::nullopt }),
                reference.rate({ study::dealloying::Event::dissolution, Ag, 9 }));
        };

        "classify does not yet invent a path-specific saddle"_test = [] {
            Elements lattice{ lattice::Specification{
                .unit_cell = lattice::UnitCell::conventional<lattice::Bravais::cF>(400_pm),
                .orientation = { 0, 0, 1 },
                .scale = lattice::Parameters::all(1600_pm),
                .periodic_boundaries = math::Axis::x | math::Axis::y | math::Axis::z
            } };
            lattice.fill(Au);
            auto source{lattice.site(0)};
            auto target{*lattice.neighbors(source).begin()};
            lattice.set_element(target.index(), chemistry::Element::none);

            kinetics::gtc::GTC model;
            const auto desc{model.classify(study::dealloying::Event::diffusion,
                event::Location{source.index(), target.index()}, lattice)};
            ut::expect(desc.event == study::dealloying::Event::diffusion);
            ut::expect(desc.element == Au);
            ut::expect(desc.coordination == source.coordination());
            ut::expect(not desc.transition_state_coordination.has_value());
        };

        "canonical eighteen-site mask is invariant across FCC hop directions"_test = [] {
            Elements lattice{ lattice::Specification{
                .unit_cell = lattice::UnitCell::conventional<lattice::Bravais::cF>(400_pm),
                .orientation = { 0, 0, 1 },
                .scale = lattice::Parameters::all(1600_pm),
                .periodic_boundaries = math::Axis::x | math::Axis::y | math::Axis::z
            } };
            lattice.fill(Au);

            kinetics::gtc::FccEnvironment const mapping{lattice.shared_geometry()};
            auto source{lattice.site(0)};
            std::size_t directions{};
            for (auto target:lattice.neighbors(source))
            {
                if (target.index()==source.index())
                    continue;
                lattice.set_element(target.index(),chemistry::Element::none);
                ut::expect(mapping.classify(source.index(),target.index(),lattice) ==
                    kinetics::gtc::FccEnvironment::full_mask);
                lattice.set_element(target.index(),Au);
                ++directions;
            }
            ut::expect(directions == 12)
                << "full periodic FCC source has twelve crystallographic directions";
        };

        "path cache requires occupied supports and reuses the same mask"_test = [] {
            using kinetics::gtc::saddle_coordination;
            ut::expect(saddle_coordination(0) == 0.0);
            ut::expect(kinetics::gtc::final_coordination(0) == 0u);

            // Bit 14 is a target-only neighbor in the fixed lexicographic
            // FCC layout. A single support cannot form an admissible arc.
            // The straight-hop midpoint has a finite Gaussian weight.
            const std::uint32_t target_only{1u<<14};
            const double distance_ratio{std::sqrt(1.25)};
            const double expected{std::exp(-std::pow(6.0*(distance_ratio-1.0),2))};
            ut::expect(kinetics::gtc::final_coordination(target_only) == 1u);
            ut::expect(std::abs(saddle_coordination(target_only)-expected) < 1e-6);

            // Bit 9 is source-only, so the final site has zero bonds.
            // Even with a positive midpoint weight, E_final is the maximum.
            ut::expect(kinetics::gtc::final_coordination(1u<<9) == 0u);
            ut::expect(saddle_coordination(1u<<9) == 0.0);

            // Bits 6 and 7 form a direct one-segment arc supported by two
            // shared FCC neighbors. Its effective coordination and final
            // lattice coordination are both two, providing an exact reference.
            const std::uint32_t direct_arc{(1u<<6)|(1u<<7)};
            ut::expect(kinetics::gtc::final_coordination(direct_arc) == 2u);
            ut::expect(std::abs(saddle_coordination(direct_arc)-2.0) < 1e-5);

            // At least one pair among the four common FCC neighbors must
            // support an admissible one-segment path.
            constexpr std::array<unsigned,4> common{6,7,10,11};
            bool found{};
            for (std::size_t i{};i<common.size();++i)
                for (std::size_t j{i+1};j<common.size();++j)
                {
                    auto const mask{(1u<<common[i])|(1u<<common[j])};
                    auto const saddle{saddle_coordination(mask)};
                    if (saddle > 0.0)
                    {
                        ut::expect(saddle_coordination(mask) == saddle);
                        ut::expect(saddle <= static_cast<double>(
                            kinetics::gtc::final_coordination(mask)));
                        found=true;
                    }
                }
            ut::expect(found);
            ut::expect(ut::throws<std::invalid_argument>([] {
                (void)saddle_coordination(1u<<18);
            }));
        };

        "cached admissible path affects the kinetic diffusion rate"_test = [] {
            kinetics::gtc::GTC model;
            model.set_temperature(300_K).set_potential(0.85_V);

            constexpr std::array<unsigned,4> common{6,7,10,11};
            bool found{};
            for (std::size_t i{};i<common.size();++i)
                for (std::size_t j{i+1};j<common.size();++j)
                    for (std::size_t k{j+1};k<common.size();++k)
                {
                    // A third occupied common neighbor contributes to the
                    // Gaussian energy while another pair supports the arc.
                    std::uint32_t const mask{
                        (1u<<common[i])|(1u<<common[j])|(1u<<common[k])};
                    auto const saddle{kinetics::gtc::saddle_coordination(mask)};
                    if (std::abs(saddle-2.0)<1e-3)
                        continue;

                    kinetics::gtc::GTC::Descriptor with_path{
                        study::dealloying::Event::diffusion,Au,6,std::nullopt,mask};
                    kinetics::gtc::GTC::Descriptor baseline{
                        study::dealloying::Event::diffusion,Au,6,2.0,mask};
                    ut::expect(model.rate(with_path) != model.rate(baseline));
                    ut::expect(model.key(with_path) != model.key(baseline));
                    found=true;
                    break;
                }
            ut::expect(found);
        };

        "explicit transition state is capped by the final lattice-site energy"_test = [] {
            kinetics::gtc::GTC model;
            model.set_temperature(300_K).set_potential(0.85_V);
            const std::uint32_t target_only{1u<<14};
            // Only one target neighbor remains: any larger path coordination
            // must give the same rate as n_TS=1.
            expect_rate(
                model.rate({study::dealloying::Event::diffusion,Au,6,100.0,target_only}),
                model.rate({study::dealloying::Event::diffusion,Au,6,1.0,target_only}));
        };

        "Gaussian support weight uses the distance descriptor of Eq. 1.44"_test = [] {
            using kinetics::gtc::distance_weight;
            ut::expect(std::abs(distance_weight(1_nm, 1_nm) - 1.0) < 1e-12);
            ut::expect(std::abs(distance_weight(1_nm + 1_nm / 6u, 1_nm) -
                std::exp(-1.0)) < 1e-12);
            ut::expect(ut::throws<std::domain_error>([] {
                (void)distance_weight(1_nm, 1_nm, 0.0);
            }));
        };


        "sparse canonical masks are bijective for every hop and rotated boundaries"_test = [] {
            using kinetics::gtc::FccEnvironment;
            for (auto indices : {lattice::MillerIndices{0,0,1}, lattice::MillerIndices{1,1,1}})
            {
                Elements lattice{ lattice::Specification{
                    .unit_cell = lattice::UnitCell::conventional<lattice::Bravais::cF>(400_pm),
                    .orientation = indices,
                    .scale = lattice::Parameters::all(2400_pm),
                    .periodic_boundaries = math::Axis::x | math::Axis::y | math::Axis::z
                } };
                lattice.fill(Au);
                lattice.fill(chemistry::Element::none);
                auto source{lattice.site(0)};
                lattice.set_element(source.index(),Au);
                FccEnvironment mapping{lattice.shared_geometry()};
                std::size_t directions{};

                for (auto target:lattice.neighbors(source))
                {
                    std::vector<lattice::Index> spectators;
                    auto insert=[&](auto view) {
                        auto neighbor{ view.index() };
                        if (neighbor==source.index() or neighbor==target.index())
                            return;
                        if (std::ranges::find(spectators,neighbor)==spectators.end())
                            spectators.push_back(neighbor);
                    };
                    for (auto neighbor:lattice.neighbors(source))
                        insert(neighbor);
                    for (auto neighbor:lattice.neighbors(target))
                        insert(neighbor);
                    ut::expect(spectators.size()==18u);

                    std::uint32_t seen{};
                    for (auto spectator:spectators)
                    {
                        lattice.set_element(spectator,Au);
                        auto const mask{mapping.classify(source.index(),target.index(),lattice)};
                        ut::expect(std::popcount(mask)==1)
                            << "one occupied spectator gives one bit";
                        ut::expect((seen & mask)==0u)
                            << "different physical spectators have different bits";
                        seen |= mask;
                        lattice.set_element(spectator,chemistry::Element::none);
                    }
                    ut::expect(seen==FccEnvironment::full_mask)
                        << "all eighteen canonical bits are represented";
                    ++directions;
                }
                ut::expect(directions==12u);
            }
        };

        "reverse FCC diffusion satisfies detailed balance for asymmetric environments"_test = [] {
            Elements lattice{ lattice::Specification{
                .unit_cell = lattice::UnitCell::conventional<lattice::Bravais::cF>(400_pm),
                .orientation = { 0, 0, 1 },
                .scale = lattice::Parameters::all(1600_pm),
                .periodic_boundaries = math::Axis::x | math::Axis::y | math::Axis::z
            } };
            lattice.fill(Au);
            auto source{lattice.site(0)};
            kinetics::gtc::GTC model;
            kinetics::PowerLawBondEnergy binding;
            model.set_temperature(300_K);
            const auto thermal{physics::equation::kinetics::thermal_energy(300_K)};

            for (auto target:lattice.neighbors(source))
                for (unsigned pattern{};pattern<4;++pattern)
                {
                    lattice.fill(chemistry::Element::none);
                    lattice.set_element(source.index(),Au);
                    std::vector<lattice::Index> spectators;
                    auto insert=[&](auto view) {
                        auto neighbor{ view.index() };
                        if (neighbor==source.index() or neighbor==target.index() or
                            std::ranges::find(spectators,neighbor)!=spectators.end())
                            return;
                        spectators.push_back(neighbor);
                    };
                    for (auto neighbor:lattice.neighbors(source))
                        insert(neighbor);
                    for (auto neighbor:lattice.neighbors(target))
                        insert(neighbor);
                    std::ranges::sort(spectators);
                    for (std::size_t i{};i<spectators.size();++i)
                        if ((i*7+pattern*3)%11 < 6)
                            lattice.set_element(spectators[i],Au);

                    const auto forward{model.classify(study::dealloying::Event::diffusion,
                        event::Location{source.index(),target.index()},lattice)};
                    const auto r_forward{model.rate(forward).value()};
                    const auto initial_binding{binding.lattice_energy_barrier(
                        {study::dealloying::Event::dissolution,Au,source.coordination()})};

                    lattice.set_element(source.index(),chemistry::Element::none);
                    lattice.set_element(target.index(),Au);
                    const auto reverse{model.classify(study::dealloying::Event::diffusion,
                        event::Location{target.index(),source.index()},lattice)};
                    const auto r_reverse{model.rate(reverse).value()};
                    const auto final_binding{binding.lattice_energy_barrier(
                        {study::dealloying::Event::dissolution,Au,target.coordination()})};

                    const double expected{(final_binding-initial_binding)/thermal};
                    const double actual{std::log(r_forward)-std::log(r_reverse)};
                    ut::expect(std::abs(actual-expected)<1e-5)
                        << "detailed balance for directed hop and occupancy pattern";
                }
        };

        "GTC incremental rates agree with full reconstruction after every event"_test = [] {
            GtcSimulation simulation{gtc_setup()};
            simulation::AnalysisPlan<kmc::Simulation<GtcModel>> plan;
            plan.add<GtcReferenceObserver>().set_target(12).set({1, 1.0});
            plan.add<simulation::limit::Rejections>().set_limit(4096);
            ut::expect(simulation.run(plan)==simulation::Status::analysed);
            ut::expect(not plan.get<simulation::limit::Rejections>().stop_requested(simulation));
            ut::expect(simulation.step()==12u);
        };

        "grouped kinetic activity equals exact class-by-class integration"_test = [] {
            GtcSimulation simulation{gtc_setup()};
            simulation::AnalysisPlan<kmc::Simulation<GtcModel>> plan;
            plan.add<GtcReferenceObserver>().set_target(8).set({1, 1.0});
            plan.add<simulation::limit::Rejections>().set_limit(4096);
            auto& grouped{plan.add<kmc::observer::GroupedKineticActivity>()};
            auto& detailed{plan.add<kmc::observer::KineticActivity>()};
            grouped.set({1,1.0});
            detailed.set({1,1.0});
            ut::expect(simulation.run(plan)==simulation::Status::analysed);
            ut::expect(not plan.get<simulation::limit::Rejections>().stop_requested(simulation));

            auto const& grouped_data{grouped.last_data()};
            auto const& detailed_data{detailed.last_data()};
            ut::expect(grouped_data.samples==detailed_data.samples);
            ut::expect(std::abs(grouped_data.residence_time.value()-
                detailed_data.residence_time.value())<1e-12);

            using Group = kmc::observer::GroupedKineticActivity<GtcSimulation>::Group;
            std::map<Group,std::pair<double,double>> expected;
            for (std::size_t key{1};key<detailed_data.classes.size();++key)
            {
                auto const& activity{detailed_data.classes[key]};
                if (activity.activity_fraction==0.0 and activity.activity_time.value()==0.0)
                    continue;
                auto const& descriptor{simulation.model().kinetics().descriptor(
                    static_cast<kmc::RateClassKey>(key))};
                auto& sum{expected[Group{
                    descriptor.event,descriptor.element,descriptor.coordination}]};
                sum.first += activity.activity_fraction;
                sum.second += activity.activity_time.value();
            }
            for (auto const& [key, sum]:expected)
            {
                auto it{grouped_data.groups.find(key)};
                ut::expect(it!=grouped_data.groups.end());
                if (it==grouped_data.groups.end())
                    continue;
                const double frac_error{std::abs(it->second.activity_fraction-sum.first)};
                const double time_error{std::abs(it->second.activity_time-sum.second)};
                ut::expect(frac_error<1e-8) << "grouped activity fraction";
                ut::expect(time_error<1e-8*std::max(1.0,std::abs(sum.second)))
                    << "grouped residence time";
            }
        };

        "GTC CSV labels distinguish occupancy masks and expose the effective saddle"_test = [] {
            using Descriptor=kinetics::gtc::GTC::Descriptor;
            Descriptor first{study::dealloying::Event::diffusion,Au,6,std::nullopt,1u<<14};
            auto second{first};
            second.environment=1u<<9;
            const auto label_a{kmc::observer::DescriptorFormat<Descriptor>::label(first)};
            const auto label_b{kmc::observer::DescriptorFormat<Descriptor>::label(second)};
            ut::expect(label_a!=label_b);
            ut::expect(label_a.find("mask=0x")!=std::string::npos);
            ut::expect(label_a.find("nTS=")!=std::string::npos);
        };

        "nonfinite saddle coordinate is rejected before caching"_test = [] {
            kinetics::gtc::GTC model;
            kinetics::gtc::GTC::Descriptor desc{study::dealloying::Event::diffusion, Au, 6,
                std::numeric_limits<double>::quiet_NaN()};
            ut::expect(ut::throws<std::domain_error>([&] {(void)model.key(desc);}));
        };
    };
}

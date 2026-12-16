#include "kmc/kinetics.h"
#include "kmc/class_populations.h"
#include "kmc/processes.h"
#include <boost/ut.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <utility>
#include <vector>
#include "physics/physics.h"

using physics::Ratio;

namespace ut = boost::ut;
using namespace boost::ut::literals;
using namespace physics::unit::literals;

namespace
{
    using namespace kmc;

    struct ProbeState
    {
        lattice::Index site(lattice::Index index) const { return index; }
        lattice::Index changed{};
    };

    struct Probe
    {
        static constexpr auto slot_layout{ SlotLayout::site };
        static constexpr std::size_t slot_count{ 2 };
        static constexpr std::string_view name{ "probe" };

        bool is_candidate(lattice::Index) const { return true; }
        void execute(std::span<lattice::Neighborhood const> sites, ProbeState& state) const
        {
            state.changed = sites[0].index();
        }
        std::string settings() const { return {}; }
    };

    struct SecondProbe : Probe
    {
        static constexpr std::string_view name{ "second_probe" };
        static constexpr std::size_t slot_count{ 1 };
    };

    static_assert(IsProcess<Probe, ProbeState>);
    static_assert(Processes<Probe, SecondProbe>::compatible<ProbeState>);

    ut::suite<"kmc.kinetics"> tests = [] {
        "class populations retain only net changes and reset subscriptions"_test = [] {
            ClassPopulations<2> populations;
            populations.resize(3);
            ut::expect(populations.configure({ false, true, false }));
            ut::expect(populations.enabled(1) and not populations.enabled(2));
            populations.count(1);
            populations.count(1);
            populations.count(2);

            populations.begin_event();
            populations.update(1, -1);
            populations.update(2, 2);
            populations.update(1, 1);
            populations.resize(4);
            populations.update(3, 1);
            populations.finish_event();

            ut::expect(populations.counts() == std::vector<std::size_t>{ 0, 2, 3, 1 });
            ut::expect(populations.changes() == RateClassKeys{ 2, 3 });

            populations.begin_event();
            populations.update(1, -1);
            populations.finish_event();
            ut::expect(populations.changes() == RateClassKeys{ 1 });
            ut::expect(not populations.configure({ false, true, false }));
            ut::expect(populations.counts()[1] == 1u);
            ut::expect(populations.configure({ false, false, true }));
            ut::expect(populations.counts() == std::vector<std::size_t>{ 0, 0, 0, 0 });
            ut::expect(populations.changes().empty());
        };


        "process IDs are independent of slot offsets and event locations use indices"_test = [] {
            Processes<Probe, SecondProbe> processes;
            ProbeState state;
            constexpr lattice::Index source{ 7 };

            const lattice::Neighborhood neighbors{ source, {} };
            const std::array sites{ neighbors };
            std::size_t visits{};
            for (SlotId slot{}; slot < processes.slot_count; ++slot)
                processes.visit(slot, [&](auto const& process, SlotId local, ProcessId id) {
                    ++visits;
                    const auto record{ kmc::make_record(process, local, id, neighbors, state,
                        slot < 2 ? RateClassKey{1} : RateClassKey{2}) };
                    ut::expect(record.process == (slot < 2 ? ProcessId{1} : ProcessId{2}));
                    ut::expect(record.location().source() == source);
                    ut::expect(record.sites().size() == 1u);
                    if (slot == 2)
                        process.execute(sites, state);
                });
            ut::expect(visits == processes.slot_count);
            ut::expect(state.changed == source);
        };

        "kinetic classes reject conflicting process identities"_test = [] {
            Kinetics kinetics;
            auto rate = [] { return Rate{ 1_Hz }; };
            kinetics.register_class(1, ProcessId{1}, rate);
            ut::expect(ut::throws<std::logic_error>([&] {
                kinetics.register_class(1, ProcessId{2}, rate);
            }));
            ut::expect(ut::throws<std::logic_error>([&] {
                kinetics.register_class(2, ProcessId{}, rate);
            }));
        };
        "kinetic-class initialization is independent of its rate"_test = [] {
            KineticClass uninitialized{};
            ut::expect(not uninitialized.is_initialized());

            KineticClass initialized{ .rate = Rate{}, .process = ProcessId{1} };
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
            ut::expect(ut::eq(kinetics.register_class(2, ProcessId{2}, calculate),
                RateClassKey{ 2 }));
            ut::expect(ut::eq(kinetics.register_class(2, ProcessId{2}, calculate),
                RateClassKey{ 2 }));
            ut::expect(ut::eq(evaluations, std::size_t{ 1 }));
            ut::expect(kinetics.kinetic_classes()[2].is_initialized());
            ut::expect(kinetics.kinetic_classes()[2].rate == 3_Hz);
            ut::expect(kinetics.kinetic_classes()[2].process == ProcessId{2});
            ut::expect(not kinetics.kinetic_classes()[1].is_initialized());

            kinetics.refresh_classes([](RateClassKey key) {
                return Rate{ Ratio{ static_cast<double>(key) } * 4_Hz };
            });
            ut::expect(kinetics.kinetic_classes()[2].rate == 8_Hz);
            ut::expect(not kinetics.kinetic_classes()[1].is_initialized());
            ut::expect(ut::throws<std::logic_error>([&] {
                kinetics.register_class(0, ProcessId{1}, calculate);
            }));
        };

        "kinetic registration and refresh reject invalid rates"_test = [] {
            Kinetics kinetics;
            for (auto invalid : { Rate{ -1.0 },
                                 Rate{ std::numeric_limits<double>::infinity() },
                                 Rate{ std::numeric_limits<double>::quiet_NaN() } })
            {
                ut::expect(ut::throws<std::domain_error>([&] {
                    kinetics.register_class(1, ProcessId{1}, [=] { return invalid; });
                }));
                ut::expect(not kinetics.kinetic_classes()[1].is_initialized());
            }

            kinetics.register_class(1, ProcessId{1}, [] { return Rate{}; });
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
    };
}

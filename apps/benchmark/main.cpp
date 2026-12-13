#include "dealloying/analysis/plans.h"
#include "dealloying/setups/setups.h"
#include "magnetism/analysis/plans.h"
#include "magnetism/hamiltonian/classical.h"
#include "magnetism/setups/setups.h"
#include "catalysis/analysis/plans.h"
#include "catalysis/setups/setups.h"
#include "simulation/limit.h"
#include "utility/build_info.h"
#include "utility/process.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <numeric>
#include <optional>
#include <print>
#include <stdexcept>
#include <string_view>
#include <vector>

using namespace physics::unit::literals;

namespace
{
    using Clock = std::chrono::steady_clock;
    namespace fs = std::filesystem;

    constexpr simulation::Step target_steps{100'000};
    constexpr simulation::Step warmup_steps{1'000};
    constexpr std::size_t measured_runs{3};
    constexpr simulation::Seed seed{1, 2, 3, 4, 5, 6, 7, 8};
    lattice::Representation representation{lattice::Representation::automatic};

    enum class Workload { minimal, analysis };
    constexpr std::string_view name(Workload workload)
    {
        switch (workload)
        {
            case Workload::minimal: return "minimal";
            case Workload::analysis: return "analysis";
        }
        return {};
    }

    struct Measurement
    {
        double geometry_seconds{}, initialization_seconds{}, execution_seconds{};
        std::size_t sites{}, resident_bytes{};
        simulation::Step accepted{}, attempts{}, target{};
        std::optional<double> physical_time;
        std::size_t observers{};
    };

    template <class Simulation_, class Factory_>
    Measurement measure(typename Simulation_::Setup const& setup, Factory_ const& factory,
        Workload workload, simulation::Step target)
    {
        using Plan = simulation::AnalysisPlan<Simulation_>;
        constexpr bool attempt_based{simulation::sampling_step_name<Simulation_>() == "attempt"};

        Plan plan = workload == Workload::minimal ? Plan{} : factory(fs::path{});
        // All profiles have the same stopping condition and initial seed.
        if constexpr (attempt_based)
            plan.template add<simulation::limit::Attempts>().set_limit(target);
        else
            plan.template add<simulation::limit::Steps>().set_limit(target);

        if (workload != Workload::minimal)
            plan.set_snapshot_consumer([](typename Plan::Observer const& observer, Simulation_ const&) {
                // Exercise scientific observable construction, but not history
                // storage, GUI synchronization, rendering or disk output.
                simulation::Observables data;
                observer.describe(data);
            });

        auto prepared{setup};
        prepared.prepare_geometry(plan);
        const auto start{Clock::now()};
        lattice::GeometryCache cache;
        auto const geometry{cache.get({*prepared.geometry, prepared.required_geometry_data()})};
        const auto geometry_done{Clock::now()};
        Simulation_ sim{prepared, &cache};
        const auto initialized{Clock::now()};

        const auto status{sim.run(plan)};
        if (status != simulation::Status::analysed or simulation::sampling_step(sim) != target)
            throw std::runtime_error{"Benchmark stopped before reaching its sampling limit."};

        Measurement result{
            .geometry_seconds = std::chrono::duration<double>{geometry_done - start}.count(),
            .initialization_seconds = std::chrono::duration<double>{initialized - geometry_done}.count(),
            .execution_seconds = sim.run_duration().value(),
            .sites = geometry->size(),
            .resident_bytes = utility::process::memory().resident_bytes,
            .accepted = sim.step(),
            .attempts = sim.attempts(),
            .target = target,
            .observers = plan.size()
        };
        if constexpr (requires { sim.time().value(); })
            result.physical_time = sim.time().value();
        return result;
    }

    template <class Function_>
    void print_statistics(std::string_view label, std::vector<Measurement> const& samples,
        Function_ value, std::string_view unit)
    {
        double mean{}, squared{};
        for (auto const& sample : samples) mean += value(sample);
        mean /= static_cast<double>(samples.size());
        for (auto const& sample : samples)
        {
            const auto difference{value(sample) - mean};
            squared += difference * difference;
        }
        const auto deviation{samples.size() > 1 ?
            std::sqrt(squared / static_cast<double>(samples.size() - 1)) : 0.};
        std::println("  {:<29} {:.3f} +/- {:.3f} {}", label, mean, deviation, unit);
    }

    void report(Workload workload, std::vector<Measurement> const& samples, bool attempt_based)
    {
        auto const& first{samples.front()};
        std::println("\n  {} | {} observers (including limit)", name(workload), first.observers);
        print_statistics("Geometry construction", samples, [](auto const& m) { return m.geometry_seconds; }, "s");
        print_statistics("Simulation initialization", samples, [](auto const& m) { return m.initialization_seconds; }, "s");
        print_statistics("Simulation runtime", samples, [](auto const& m) { return m.execution_seconds; }, "s");
        print_statistics(attempt_based ? "Time per attempt" : "Time per accepted step", samples,
            [](auto const& m) { return 1.e9 * m.execution_seconds / m.target; }, "ns");
        if (not attempt_based)
            print_statistics("Time per attempted event", samples,
                [](auto const& m) { return 1.e9 * m.execution_seconds / m.attempts; }, "ns");
        print_statistics(attempt_based ? "Attempts per second" : "Accepted steps per second", samples,
            [](auto const& m) { return static_cast<double>(m.target) / m.execution_seconds; }, "");
        print_statistics("Rejection fraction", samples,
            [](auto const& m) { return 100. * (m.attempts - m.accepted) / m.attempts; }, "%");
        const auto resident{std::ranges::max(samples, {}, &Measurement::resident_bytes).resident_bytes};
        std::println("  {:<29} {:.3f} MiB ({:.2f} B/site)", "Process resident memory",
            resident / (1024. * 1024.), static_cast<double>(resident) / first.sites);
        if (first.physical_time)
            std::println("  {:<29} {:.8g} (model time units)", "Final simulation time", *first.physical_time);
        std::println("  Accepted / attempted: {} / {}", first.accepted, first.attempts);
    }

    void verify_same_trajectory(Measurement const& a, Measurement const& b)
    {
        if (a.sites != b.sites or a.accepted != b.accepted or a.attempts != b.attempts
            or a.physical_time != b.physical_time)
            throw std::runtime_error{"Paired benchmark runs disagree on final counters or time."};
    }

    // Factory return type determines the simulation; no runtime model registry.
    template <class Model_, class Factory_>
    void benchmark(std::string_view label, simulation::Setup<Model_> setup, Factory_ factory,
        simulation::Step target = target_steps)
    {
        using Plan = decltype(factory(fs::path{}));
        using Simulation = typename Plan::Simulation;
        constexpr bool attempt_based{simulation::sampling_step_name<Simulation>() == "attempt"};
        setup.seed = seed;
        setup.geometry->representation = representation;
        std::println("\n=== {} | {} | {} {}s/run ===", label, Simulation::algorithm_name, target,
            attempt_based ? "attempt" : "accepted step");
        std::println("  Geometry representation: {}", magic_enum::enum_name(setup.geometry->representation));
        if constexpr (requires { Simulation::caches_site_rates; })
            std::println("  Site-rate cache: {}", Simulation::caches_site_rates);

        constexpr std::array profiles{Workload::minimal, Workload::analysis};
        std::array<std::vector<Measurement>, profiles.size()> samples;
        // Each workload gets a disposable warm-up on the same geometry.
        // Measured runs restart from the original seeded state.
        for (auto profile : profiles)
            (void)measure<Simulation>(setup, factory, profile, warmup_steps);

        for (std::size_t run{}; run < measured_runs; ++run)
        {
            // Alternate order to reduce systematic thermal/frequency bias.
            for (std::size_t offset{}; offset < profiles.size(); ++offset)
            {
                const auto i{run % 2 == 0 ? offset : profiles.size() - 1 - offset};
                const auto profile{profiles[i]};
                std::println("  Run {}/{}: {}", run + 1, measured_runs, name(profile));
                auto result{measure<Simulation>(setup, factory, profile, target)};
                if (not samples[i].empty()) verify_same_trajectory(samples[i].front(), result);
                samples[i].push_back(result);
            }
            verify_same_trajectory(samples[0].back(), samples[1].back());
        }

        std::println("  Lattice sites: {}", samples.front().front().sites);
        for (std::size_t i{}; i < profiles.size(); ++i)
            report(profiles[i], samples[i], attempt_based);

        const auto total = [](auto const& s) {
            return std::accumulate(s.begin(), s.end(), 0., [](double sum, auto const& m) {
                return sum + m.execution_seconds;
            });
        };
        const auto ratio{total(samples[1]) / total(samples[0])};
        std::println("\n  Scientific analysis / minimal runtime: {:.3f}x ({:+.1f}%)",
            ratio, 100. * (ratio - 1.));
        std::println("  Process lifetime peak: {:.3f} MiB",
            utility::process::memory().peak_resident_bytes / (1024. * 1024.));
    }
}

int main(int argc, char** argv)
{
    try
    {
        if (argc > 2) throw std::invalid_argument{"Usage: benchmark [automatic|explicit|implicit]"};
        if (argc == 2)
        {
            const std::string_view mode{argv[1]};
            if (mode == "explicit") representation = lattice::Representation::explicit_storage;
            else if (mode == "implicit") representation = lattice::Representation::implicit;
            else if (mode != "automatic")
                throw std::invalid_argument{"Usage: benchmark [automatic|explicit|implicit]"};
        }
        std::println("Kinetalis headless benchmarks\n{}", kinetalis::build_info());
        std::println("  {} measured runs; {} warm-up steps/attempts per profile; fixed seed 1..8",
            measured_runs, warmup_steps);

        namespace d = studies::dealloying;
        benchmark("dealloying-5", d::setups::internal_cavity(.10, .86_V, 300_K, 5_nm),
            d::analysis::plans::statistics);
        benchmark("dealloying-10", d::setups::internal_cavity(.10, .86_V, 300_K, 10_nm),
            d::analysis::plans::statistics);
        benchmark("dealloying-20", d::setups::internal_cavity(.10, .86_V, 300_K, 20_nm),
            d::analysis::plans::statistics);

        namespace m = studies::magnetism;
        using Model = m::Model<microstate::spin::Heisenberg, m::hamiltonian::Classical>;
        Model model{50_K};
        model.set_energy_parameters(m::energy_parameter::chiral).set_magnetic_field(1_T);
        benchmark("heisenberg", m::setups::random(model, m::setups::fcc(20_nm)),
            m::analysis::plans::statistics<Model>);

        namespace c = studies::catalysis;
        benchmark("zgb", c::setups::zgb(.45, 200), c::analysis::plans::zgb);
        benchmark("ruo2", c::setups::ruo2(), c::analysis::plans::ruo2);
        benchmark("pdo", c::setups::pdo(), c::analysis::plans::pdo);
        return 0;
    }
    catch (std::exception const& error)
    {
        std::println(stderr, "Benchmark failed: {}", error.what());
        return 1;
    }
}

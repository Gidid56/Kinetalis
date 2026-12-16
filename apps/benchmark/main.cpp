#include "dealloying/analysis/plans.h"
#include "dealloying/setups/setups.h"
#include "magnetism/analysis/plans.h"
#include "magnetism/hamiltonian/classical.h"
#include "magnetism/parameters.h"
#include "magnetism/setups/setups.h"
#include "catalysis/analysis/plans.h"
#include "catalysis/setups/setups.h"
#include "simulation/analysis_plan.h"
#include "simulation/limits.h"
#include "physics/functions.h"
#include "physics/format.h"
#include "utility/enums.h"
#include "utility/process.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <filesystem>
#include <format>
#include <optional>
#include <print>
#include <stdexcept>
#include <string>
#include <string_view>

#if defined(__linux__) && defined(__GLIBC__)
#include <malloc.h>
#endif

using namespace physics::unit::literals;

namespace
{
    using simulation::Algorithm;
    using simulation::Policy;
    using simulation::Step;
    using simulation::Duration;
    using physics::quantity::Time;
    using physics::quantity::Frequency;
    using utility::Byte;

    constexpr enums::array<Algorithm, Step> target_steps{{ 100'000, 1'000'000 }};
    constexpr std::size_t measured_runs{ 3 };
    constexpr simulation::Seed seed{ 1, 2, 3, 4, 5, 6, 7, 8 };

    void report_environment()
    {
        const auto info{ utility::process::build_info() };
        const auto setting = [info](std::string_view key) -> std::string_view {
            const auto prefix{ std::format("\n{} = ", key) };
            const auto offset{ info.find(prefix) };
            if (offset == std::string_view::npos)
                return "unknown";
            auto value{ info.substr(offset + prefix.size()) };
            value = value.substr(0, value.find('\n'));
            const auto first{ value.find_first_not_of(" \t") };
            if (first == std::string_view::npos)
                return "-";
            return value.substr(first, value.find_last_not_of(" \t") - first + 1);
        };

        std::println("Source: Kinetalis {} | {} | modified={}",
            setting("version"), setting("commit"), setting("modified"));
        std::println("Build: {} {} | {} | C++{} | {} | LTO={}",
            setting("compiler"), setting("compiler_version"), setting("configuration"),
            setting("cxx_standard"), setting("cxx_flags"), setting("lto"));

        const auto hardware{ utility::process::hardware() };
        const auto ghz = [](Frequency clock) {
            return clock > 0_Hz ? std::format("{:GHz;.2f}", clock) : "unknown";
        };
        const auto gib = [](Byte bytes) {
            return bytes != 0 ? std::format("{:.2f}", bytes / (1024. * 1024. * 1024.)) : "unknown";
        };
        const auto mib = [](Byte bytes) {
            return bytes != 0 ? std::format("{:.2f}", bytes / (1024. * 1024.)) : "unknown";
        };

        std::println("Host: {} | {} GiB RAM", hardware.host.empty() ? "unknown" : hardware.host,
            gib(hardware.memory));
        std::println("CPU: {} | {} startup mean | {} reported max",
            hardware.processor.empty() ? "unknown" : hardware.processor,
            ghz(hardware.clock), ghz(hardware.max_clock));
        std::println("Cache totals: L1 {} MiB | L2 {} MiB | L3 {} MiB",
            mib(hardware.cache[0]), mib(hardware.cache[1]), mib(hardware.cache[2]));
        std::println("Sampling: {} KMC steps | {} Metropolis attempts | timed last 80% | fixed seed 1..8",
            target_steps[Algorithm::kmc], target_steps[Algorithm::metropolis]);
    }

    enum class Mode { minimal, analysis, memory };

    struct Measurement
    {
        Duration time_per_step{};
        std::size_t sites{};
        Byte resident{};
        Step accepted{}, attempts{};
        std::optional<Time> physical_time;

        physics::Fraction rejection_fraction() const
        {
            return attempts == 0 ? 0. : static_cast<double>(attempts - accepted) / attempts;
        }

        bool same_trajectory(Measurement const& other) const
        {
            return sites == other.sites and accepted == other.accepted and attempts == other.attempts
                and physical_time == other.physical_time;
        }
    };

    template <class Simulation_>
    Measurement measure(typename Simulation_::Setup setup, typename Simulation_::AnalysisPlan plan, Mode mode)
    {
        using Plan = typename Simulation_::AnalysisPlan;
        constexpr auto target{ target_steps[Simulation_::algorithm] };
        auto& timing{ plan.template add<simulation::limit::TimedSampling>().set_limit(target).set_start(target / 5) };

        if (mode == Mode::analysis)
            plan.set_snapshot_consumer([](typename Plan::Observer const& observer, Simulation_ const&) {
                simulation::Observables data;
                observer.describe(data);
            });

        setup.prepare_geometry(plan);
        const auto geometry{ setup.create_geometry() };
        Simulation_ simulation{ setup, geometry };

        if (simulation.run(plan) != simulation::Status::analysed or
            simulation.sampling_step() != target)
            throw std::runtime_error{ "Benchmark stopped before reaching its sampling limit." };

        // Release unused heap pages before sampling RSS, outside the timed interval.
#if defined(__linux__) && defined(__GLIBC__)
        malloc_trim(0);
#endif

        Measurement result{
            .time_per_step = timing.time_per_step().value(),
            .sites = geometry->size(),
            .resident = utility::process::memory().current,
            .accepted = simulation.step(),
            .attempts = simulation.attempts()
        };
        if constexpr (Simulation_::algorithm == Algorithm::kmc)
            result.physical_time = simulation.time();
        return result;
    }

    using Samples = std::array<Measurement, measured_runs>;

    void report(std::string_view study, std::string_view model, Mode mode,
        Samples const& samples)
    {
        Duration mean{};
        for (auto const& sample : samples)
            mean += sample.time_per_step;
        mean = (mean / samples.size()).as<Duration>();

        auto squared{ Duration{}.square() };
        for (auto const& sample : samples)
            squared += (sample.time_per_step - mean).square();
        const auto deviation{ physics::sqrt(squared / (samples.size() - 1)) };

        auto const& first{ samples.front() };
        const auto resident{ std::ranges::max(samples, {}, &Measurement::resident).resident };

        std::println("{:<12} {:<24} {:<9} {:>10} {:>21} {:>10.2f} {:>12.2f}",
            study, model, magic_enum::enum_name(mode), first.sites,
            std::format("{:v:ns;.2f} +/- {:v:ns;.2f}", mean, deviation),
            100. * first.rejection_fraction().value(), static_cast<double>(resident) / first.sites);
    }

    template <class Model_, class Factory_>
    void benchmark(std::string_view study, std::string_view model, simulation::Setup<Model_> setup, Factory_ factory)
    {
        using Simulation = typename decltype(factory(std::filesystem::path{}))::Simulation;
        using Plan = typename Simulation::AnalysisPlan;
        static_assert(Simulation::policy == Policy::performance,
            "The benchmark analysis plan must use the performance policy.");
        setup.seed = seed;

        auto measure_mode = [&](Mode mode) {
            if constexpr (Simulation::algorithm == Algorithm::kmc)
                if (mode == Mode::memory)
                {
                    using MemorySimulation = kmc::Simulation<Model_, Policy::memory>;
                    return measure<MemorySimulation>(setup, typename MemorySimulation::AnalysisPlan{}, mode);
                }
            return measure<Simulation>(setup, mode == Mode::analysis ? factory(std::filesystem::path{}) : Plan{}, mode);
        };

        constexpr auto modes = [] {
            if constexpr (Simulation::algorithm == Algorithm::kmc)
                return magic_enum::enum_values<Mode>();
            else
                return std::array{ Mode::minimal, Mode::analysis };
        }();
        enums::array<Mode, Samples> samples{};
        for (std::size_t run{}; run < measured_runs; ++run)
        {
            // Alternate order to reduce systematic thermal/frequency bias.
            for (std::size_t offset{}; offset < modes.size(); ++offset)
            {
                const auto mode{ modes[run % 2 == 0 ? offset : modes.size() - 1 - offset] };
                samples[mode][run] = measure_mode(mode);
            }

            const auto& reference{ samples[Mode::minimal].front() };
            for (auto mode : modes)
                if (not reference.same_trajectory(samples[mode][run]))
                    throw std::runtime_error{ "Benchmark runs disagree on final counters or time." };
        }

        const auto label{ std::format("{} ({})", model, Simulation::algorithm_name) };
        for (auto mode : modes)
            report(study, label, mode, samples[mode]);
    }
}

int main()
{
    try
    {
        const auto started{ std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now()) };
        std::println("Kinetalis benchmark | {} runs | mean +/- sample SD", measured_runs);
        std::println("Executed: {:%FT%T}Z", started);
        report_environment();
        std::println("");
        std::println("{:<12} {:<24} {:<9} {:>10} {:>21} {:>10} {:>12}",
            "Study", "Model", "Mode", "Sites", "ns/step", "Reject (%)", "RSS (B/site)");
        std::println("{}", std::string(104, '-'));

        namespace dealloying = study::dealloying;
        for (auto cells : { 25., 50., 100. })
        {
            auto setup{ dealloying::setup::internal_cavity(.10, .86_V, 300_K) };
            setup.geometry->scale = math::Vector<3>::all(cells);
            benchmark("dealloying", "internal_cavity", setup, dealloying::analysis::plan::statistics);
        }

        namespace magnetism = study::magnetism;
        using Model = magnetism::Model<microstate::spin::Heisenberg, magnetism::hamiltonian::Classical>;
        Model model{ 50_K };
        model.hamiltonian().set(magnetism::hamiltonian::chiral);
        model.hamiltonian().set_magnetic_field(1_T);
        benchmark("magnetism", "heisenberg", magnetism::setup::random(model, magnetism::setup::fcc(20_nm)),
            magnetism::analysis::plan::statistics<Model>);

        namespace catalysis = study::catalysis;
        benchmark("catalysis", "zgb", catalysis::setup::zgb(.45, 200), catalysis::analysis::plan::zgb);
        benchmark("catalysis", "ruo2", catalysis::setup::ruo2(), catalysis::analysis::plan::ruo2);
        benchmark("catalysis", "pdo", catalysis::setup::pdo(), catalysis::analysis::plan::pdo);
        return 0;
    }
    catch (std::exception const& error)
    {
        std::println(stderr, "Benchmark failed: {}", error.what());
        return 1;
    }
}

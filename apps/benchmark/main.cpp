#include "dealloying/analysis/plans.h"
#include "dealloying/setups/setups.h"
#include "magnetism/analysis/plans.h"
#include "magnetism/hamiltonian/classical.h"
#include "magnetism/setups/setups.h"
#include "catalysis/analysis/plans.h"
#include "catalysis/setups/setups.h"
#include "simulation/analysis_plan.h"
#include "physics/functions.h"
#include "physics/format.h"
#include "utility/enums.h"
#include "utility/process.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <filesystem>
#include <format>
#include <optional>
#include <print>
#include <stdexcept>
#include <string>
#include <string_view>

using namespace physics::unit::literals;

namespace
{
    using simulation::Algorithm;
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

    enum class Workload { minimal, analysis };

    // The usual stopping predicate also captures the timing boundary once.
    template <class Simulation_>
    class SamplingLimit final : public simulation::Observer<Simulation_>
    {
    public:
        static constexpr auto target{ target_steps[Simulation_::algorithm] };
        static constexpr auto start{ target / 5 };

        std::string_view name() const override { return "sampling_limit"; }
        bool observes_snapshots() const override { return false; }
        bool observes_stopping() const override { return true; }

        bool stop_requested(Simulation_ const& simulation) const override
        {
            if (simulation.sampling_step() < next_step_)
                return false;
            if (next_step_ == target)
                return true;

            initial_duration_ = simulation.run_duration();
            next_step_ = target;
            return false;
        }

        Duration time_per_step(Simulation_ const& simulation) const
        {
            return ((simulation.run_duration() - initial_duration_) / (target - start))
                .template as<Duration>();
        }

    private:
        mutable Step next_step_{ start };
        mutable Duration initial_duration_{};
    };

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

    template <class Simulation_, class Factory_>
    Measurement measure(typename Simulation_::Setup setup, Factory_ const& factory, Workload workload)
    {
        using Plan = simulation::AnalysisPlan<Simulation_>;

        Plan plan = workload == Workload::minimal ? Plan{} : factory(std::filesystem::path{});
        auto& limit{ plan.template add<SamplingLimit>() };

        if (workload == Workload::analysis)
            plan.set_snapshot_consumer([](typename Plan::Observer const& observer, Simulation_ const&) {
                simulation::Observables data;
                observer.describe(data);
            });

        setup.prepare_geometry(plan);
        const auto geometry{ setup.create_geometry() };
        Simulation_ simulation{ setup, geometry };

        if (simulation.run(plan) != simulation::Status::analysed or
            simulation.sampling_step() != limit.target)
            throw std::runtime_error{ "Benchmark stopped before reaching its sampling limit." };

        Measurement result{
            .time_per_step = limit.time_per_step(simulation),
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

    void report(std::string_view study, std::string_view model, Workload workload,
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
            study, model, magic_enum::enum_name(workload), first.sites,
            std::format("{:v:ns;.2f} +/- {:v:ns;.2f}", mean, deviation),
            100. * first.rejection_fraction().value(), static_cast<double>(resident) / first.sites);
    }

    template <class Model_, class Factory_>
    void benchmark(std::string_view study, std::string_view model, simulation::Setup<Model_> setup, Factory_ factory)
    {
        using Simulation = typename decltype(factory(std::filesystem::path{}))::Simulation;
        setup.seed = seed;

        constexpr auto workloads{ magic_enum::enum_values<Workload>() };
        enums::array<Workload, Samples> samples{};
        for (std::size_t run{}; run < measured_runs; ++run)
        {
            // Alternate order to reduce systematic thermal/frequency bias.
            for (std::size_t offset{}; offset < workloads.size(); ++offset)
            {
                const auto workload{ workloads[run % 2 == 0 ? offset : workloads.size() - 1 - offset] };
                samples[workload][run] = measure<Simulation>(setup, factory, workload);
            }

            const auto& reference{ samples[Workload::minimal].front() };
            for (auto workload : workloads)
                if (not reference.same_trajectory(samples[workload][run]))
                    throw std::runtime_error{ "Benchmark runs disagree on final counters or time." };
        }

        const auto label{ std::format("{} ({})", model, Simulation::algorithm_name) };
        for (auto workload : workloads)
            report(study, label, workload, samples[workload]);
    }
}

int main()
{
    try
    {
        std::println("Kinetalis benchmark | {} runs | mean +/- sample SD", measured_runs);
        report_environment();
        std::println("");
        std::println("{:<12} {:<24} {:<9} {:>10} {:>21} {:>10} {:>12}",
            "Study", "Model", "Mode", "Sites", "ns/step", "Reject (%)", "RSS (B/site)");
        std::println("{}", std::string(104, '-'));

        namespace dealloying = studies::dealloying;
        for (auto cells : { 25., 50., 100. })
        {
            auto setup{ dealloying::setups::internal_cavity(.10, .86_V, 300_K) };
            setup.geometry->scale = math::Vector<3>::all(cells);
            benchmark("dealloying", "internal_cavity", setup, dealloying::analysis::plans::statistics);
        }

        namespace magnetism = studies::magnetism;
        using Model = magnetism::Model<microstate::spin::Heisenberg, magnetism::hamiltonian::Classical>;
        Model model{ 50_K };
        model.hamiltonian().set_energy_parameters(magnetism::energy_parameter::chiral);
        model.set_magnetic_field(1_T);
        benchmark("magnetism", "heisenberg", magnetism::setups::random(model, magnetism::setups::fcc(20_nm)),
            magnetism::analysis::plans::statistics<Model>);

        namespace catalysis = studies::catalysis;
        benchmark("catalysis", "zgb", catalysis::setups::zgb(.45, 200), catalysis::analysis::plans::zgb);
        benchmark("catalysis", "ruo2", catalysis::setups::ruo2(), catalysis::analysis::plans::ruo2);
        benchmark("catalysis", "pdo", catalysis::setups::pdo(), catalysis::analysis::plans::pdo);
        return 0;
    }
    catch (std::exception const& error)
    {
        std::println(stderr, "Benchmark failed: {}", error.what());
        return 1;
    }
}

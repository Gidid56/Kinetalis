#include "dealloying/analysis/plans.h"
#include "dealloying/setups/setups.h"
#include "magnetism/analysis/plans.h"
#include "magnetism/hamiltonian/classical.h"
#include "magnetism/setups/setups.h"
#include "catalysis/analysis/plans.h"
#include "catalysis/setups/setups.h"
#include "simulation/limit.h"
#include "utility/process.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <format>
#include <numeric>
#include <optional>
#include <print>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

using namespace physics::unit::literals;

namespace
{
    namespace fs = std::filesystem;

    constexpr simulation::Step target_steps{100'000};
    constexpr simulation::Step warmup_steps{1'000};
    constexpr std::size_t measured_runs{ 3 };
    constexpr simulation::Seed seed{ 1, 2, 3, 4, 5, 6, 7, 8 };

    enum class Workload { minimal, analysis };
    struct Measurement
    {
        double ns_per_step{};
        std::size_t sites{}, resident_bytes{};
        simulation::Step accepted{}, attempts{};
        std::optional<double> physical_time;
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

        auto prepared{ setup };
        prepared.prepare_geometry(plan);
        auto const geometry{ prepared.create_geometry() };
        Simulation_ sim{ prepared, geometry };

        const auto status{ sim.run(plan) };
        if (status != simulation::Status::analysed or simulation::sampling_step(sim) != target)
            throw std::runtime_error{"Benchmark stopped before reaching its sampling limit."};

        Measurement result{
            .ns_per_step = 1.e9 * sim.run_duration().value() / target,
            .sites = geometry->size(),
            .resident_bytes = utility::process::memory().resident_bytes,
            .accepted = sim.step(),
            .attempts = sim.attempts()
        };
        if constexpr (requires { sim.time().value(); })
            result.physical_time = sim.time().value();
        return result;
    }

    void report(std::string_view model, std::string_view algo, Workload workload,
        std::vector<Measurement> const& samples)
    {
        const auto mean{ std::accumulate(samples.begin(), samples.end(), 0.,
            [](double sum, Measurement const& sample) { return sum + sample.ns_per_step; })
            / samples.size() };

        double squared{};
        for (auto const& sample : samples)
        {
            const auto difference{ sample.ns_per_step - mean };
            squared += difference * difference;
        }
        const auto deviation{ samples.size() > 1 ? std::sqrt(squared / (samples.size() - 1)) : 0. };

        auto const& first{ samples.front() };
        const auto rejection{ first.attempts != 0
            ? std::format("{:.2f}", 100. * (first.attempts - first.accepted) / first.attempts)
            : "-" };
        const auto resident{ std::ranges::max(samples, {}, &Measurement::resident_bytes).resident_bytes };

        std::println("{:<15} {:<10} {:>10} {:<9} {:>21} {:>10} {:>12.2f}",
            model, algo, first.sites, workload == Workload::minimal ? "minimal" : "analysis",
            std::format("{:.2f} +/- {:.2f}", mean, deviation),
            rejection, static_cast<double>(resident) / first.sites);
    }

    void verify_same_trajectory(Measurement const& a, Measurement const& b)
    {
        if (a.sites != b.sites or a.accepted != b.accepted or a.attempts != b.attempts
            or a.physical_time != b.physical_time)
            throw std::runtime_error{"Paired benchmark runs disagree on final counters or time."};
    }

    // Factory return type determines the simulation; no runtime model registry.
    template <class Model_, class Factory_>
    void benchmark(std::string_view model, simulation::Setup<Model_> setup, Factory_ factory,
        simulation::Step target = target_steps)
    {
        using Plan = decltype(factory(fs::path{}));
        using Simulation = typename Plan::Simulation;
        setup.seed = seed;
        constexpr std::array profiles{ Workload::minimal, Workload::analysis };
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
                const auto i{ run % 2 == 0 ? offset : profiles.size() - 1 - offset };
                const auto profile{ profiles[i] };
                auto result{ measure<Simulation>(setup, factory, profile, target) };
                if (not samples[i].empty())
                    verify_same_trajectory(samples[i].front(), result);
                samples[i].push_back(result);
            }
            verify_same_trajectory(samples[0].back(), samples[1].back());
        }

        for (std::size_t i{}; i < profiles.size(); ++i)
            report(model, Simulation::algorithm_name, profiles[i], samples[i]);
    }
}

int main()
{
    try
    {
        std::println("Kinetalis benchmark | {} runs | mean +/- sample SD", measured_runs);
        const auto hardware{ utility::process::hardware() };
        std::println("Host: {} | CPU: {} | {} logical CPUs | {:.2f} GiB RAM",
            hardware.host.empty() ? "unknown" : hardware.host,
            hardware.processor.empty() ? "unknown" : hardware.processor,
            hardware.logical_processors, hardware.memory_bytes / (1024. * 1024. * 1024.));
        std::println("{:<15} {:<10} {:>10} {:<9} {:>21} {:>10} {:>12}",
            "Model", "Algo", "Sites", "Mode", "ns/step", "Reject (%)", "RSS (B/site)");
        std::println("{}", std::string(93, '-'));

        namespace d = studies::dealloying;
        for (auto cells : { 25., 50., 100. })
        {
            auto setup{ d::setups::internal_cavity(.10, .86_V, 300_K) };
            setup.geometry->scale = math::Vector<3>::all(cells);
            benchmark("dealloying", setup, d::analysis::plans::statistics);
        }

        namespace m = studies::magnetism;
        using Model = m::Model<microstate::spin::Heisenberg, m::hamiltonian::Classical>;
        Model model{ 50_K };
        model.hamiltonian().set_energy_parameters(m::energy_parameter::chiral);
        model.set_magnetic_field(1_T);
        benchmark("heisenberg", m::setups::random(model, m::setups::fcc(20_nm)),
            m::analysis::plans::statistics<Model>, 1'000'000);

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

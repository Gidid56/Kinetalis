#include "dealloying/model.h"
#include "dealloying/setups/setups.h"
#include "simulation/analysis_plan.h"
#include "kmc/simulation.h"
#include "simulation/limit.h"
#include "utility/process.h"

#include <algorithm>
#include <cmath>
#include <charconv>
#include <array>
#include <chrono>
#include <cstddef>
#include <numeric>
#include <print>
#include <stdexcept>
#include <string_view>
#include <vector>

using namespace physics::unit::literals;

namespace
{
    using Clock = std::chrono::steady_clock;

    constexpr simulation::Step target_steps{ 100'000 };
    constexpr simulation::Step warmup_steps{ 1'000 };
    constexpr std::size_t measured_runs{ 5 };
    constexpr std::array box_sides{ 5_nm, 10_nm, 20_nm };
    constexpr bool retain_positions{ true };
    constexpr bool retain_basis_indices{ true };

    struct Measurement
    {
        double lattice_seconds{};
        double execution_seconds{};
        std::size_t lattice_sites{};
        std::size_t resident_bytes{};
        double rejection_fraction{};
    };

    Measurement run_simulation(decltype(10_nm) box_side, simulation::Step steps)
    {
        double lattice_seconds{};

        auto setup{ studies::dealloying::setups::internal_cavity(0.10, box_side) };
        setup.geometry->retain_positions = retain_positions;
        setup.geometry->retain_basis_indices = retain_basis_indices;
        setup.name = "KMC benchmark";
        setup.seed = simulation::Seed{ 1, 2, 3, 4, 5, 6, 7, 8 };
        setup.model.kinetics().set_temperature(300_K).set_potential(0.86_V);

        auto const init_start{ Clock::now() };
        lattice::GeometryCache cache;
        auto const geometry{ cache.get(*setup.geometry) };
        lattice_seconds = std::chrono::duration<double>{ Clock::now() - init_start }.count();
        kmc::Simulation<studies::dealloying::Model> simulation{ setup, &cache };
        auto const lattice_sites{ geometry->size() };

        studies::dealloying::AnalysisPlan plan;
        plan.add<simulation::limit::Steps>().set_limit(steps);

        auto const run_start{ Clock::now() };
        auto const status{ simulation.run(plan) };
        auto const execution_seconds{
            std::chrono::duration<double>{ Clock::now() - run_start }.count()
        };

        if (status != simulation::Status::analysed or simulation.step() != steps)
            throw std::runtime_error{ "Benchmark stopped before reaching its step limit." };

        return {
            .lattice_seconds = lattice_seconds,
            .execution_seconds = execution_seconds,
            .lattice_sites = lattice_sites,
            .resident_bytes = utility::process::memory().resident_bytes,
            .rejection_fraction = simulation.rejection_fraction().value(),
        };
    }

    struct Statistics
    {
        double mean{};
        double standard_deviation{};
    };

    Statistics summarize(std::vector<double> const& values)
    {
        if (values.empty())
            throw std::invalid_argument{ "Cannot summarize an empty benchmark sample." };

        const auto mean{ std::accumulate(values.begin(), values.end(), 0.0) / values.size() };
        double sum_squared_deviations{};
        for (const auto value : values)
            sum_squared_deviations += (value - mean) * (value - mean);

        // Sample standard deviation (Bessel's correction).
        const auto variance{
            values.size() > 1 ? sum_squared_deviations / (values.size() - 1) : 0.0
        };
        return { mean, std::sqrt(variance) };
    }

    void print_memory(std::string_view label, std::size_t bytes, std::size_t sites)
    {
        std::println("  {:<25} {:.3f} MiB ({:.2f} B/site)",
            label, static_cast<double>(bytes) / (1024.0 * 1024.0),
            static_cast<double>(bytes) / static_cast<double>(sites));
    }

    void print_timing(
        std::string_view label,
        std::vector<Measurement> const& samples,
        double Measurement::* field)
    {
        std::vector<double> values;
        values.reserve(samples.size());
        for (auto const& sample : samples)
            values.push_back(sample.*field);

        auto const stats{ summarize(values) };
        std::println("  {:<25} {:.4f} ± {:.4f} s",
            label, stats.mean, stats.standard_deviation);
    }
}

int main(int argc, char* argv[])
{
    try
    {
        std::size_t first_box{}, end_box{ box_sides.size() };
        if (argc == 2)
        {
            const std::string_view argument{ argv[1] };
            double side{};
            auto const [end, error]{ std::from_chars(argument.data(), argument.data() + argument.size(), side) };
            auto const match{ std::ranges::find_if(box_sides, [side](auto box_side) {
                return static_cast<double>(box_side / 1_nm) == side;
            }) };
            if (error != std::errc{} or end != argument.data() + argument.size() or match == box_sides.end())
                throw std::invalid_argument{ "Usage: kinetalis_benchmark [configured box side in nm]" };
            first_box = static_cast<std::size_t>(match - box_sides.begin());
            end_box = first_box + 1;
        }
        else if (argc != 1)
            throw std::invalid_argument{ "Usage: kinetalis_benchmark [configured box side in nm]" };

        std::println("KMC | Dealloying | Minimal observers");
        std::println("  Accepted steps/run: {}", target_steps);
        std::println("  Warm-up: {} accepted steps in a {:.0f} nm box",
            warmup_steps, static_cast<double>(box_sides.front() / 1_nm));
        std::println("  Measured runs per box: {}", measured_runs);
        std::println("  Retain positions: {}", retain_positions);
        std::println("  Retain basis indices: {}", retain_basis_indices);
        std::println("  Site-rate cache: {}",
            studies::dealloying::Model::cache_site_rates ? "enabled" : "disabled");
        (void)run_simulation(box_sides.front(), warmup_steps);

        for (std::size_t box_index{ first_box }; box_index < end_box; ++box_index)
        {
            auto const box_side{ box_sides[box_index] };
            std::println("\nBox side: {:.0f} nm", static_cast<double>(box_side / 1_nm));

            std::vector<Measurement> samples;
            samples.reserve(measured_runs);
            for (std::size_t i{}; i < measured_runs; ++i)
                samples.push_back(run_simulation(box_side, target_steps));

            std::println("  Lattice sites: {}", samples.front().lattice_sites);
            print_timing("Lattice construction", samples, &Measurement::lattice_seconds);
            const auto resident_bytes{ std::ranges::max(samples, {}, &Measurement::resident_bytes).resident_bytes };
            print_memory("Process resident memory", resident_bytes, samples.front().lattice_sites);
            const auto peak{ utility::process::memory().peak_resident_bytes };
            if (end_box - first_box == 1)
                print_memory("Process peak resident", peak, samples.front().lattice_sites);
            else
                std::println("  {:<25} {:.3f} MiB", "Process peak so far",
                    static_cast<double>(peak) / (1024.0 * 1024.0));

            std::vector<double> nanoseconds_per_step, rejection_fractions;
            for (auto const& sample : samples)
            {
                auto const per_step{ sample.execution_seconds * 1e9 / static_cast<double>(target_steps) };
                nanoseconds_per_step.push_back(per_step);
                rejection_fractions.push_back(sample.rejection_fraction);
            }

            auto const step_time{ summarize(nanoseconds_per_step) };
            std::println("  KMC time/step: {:.1f} ± {:.1f} ns/accepted step",
                step_time.mean, step_time.standard_deviation);
            auto const rejection{ summarize(rejection_fractions) };
            std::println("  Rejected selections: {:.2f} %",
                100.0 * rejection.mean);
        }
        return 0;
    }
    catch (std::exception const& error)
    {
        std::println(stderr, "Benchmark failed: {}", error.what());
        return 1;
    }
}

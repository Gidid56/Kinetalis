#pragma once
#include "types.h"
#include "lattice/types.h"
#include "simulation/analysis_plan.h"
#include "simulation/types.h"

#include <cstddef>
#include <filesystem>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace batch
{
    namespace campaign
    {
        struct Base
        {
            std::string name{};
            std::string seed{};
            std::size_t replicate_count{ 1 };
            Postprocessor postprocessor;

            virtual ~Base() = default;

            virtual std::size_t setup_count() const = 0;
            virtual std::string_view setup_name(std::size_t index) const = 0;
            virtual std::pair<std::string, std::string>
                observer_settings(std::filesystem::path const& path) const = 0;
            virtual void run_sample(std::size_t index, simulation::Seed const& sample_seed,
                std::filesystem::path const& path, lattice::GeometryCache& geometry_cache) const = 0;

            std::size_t sample_count() const { return setup_count() * replicate_count; }
        };

        void aggregate(std::filesystem::path const& campaign_path);
        void merge(std::filesystem::path const& campaign_path, std::string_view dataset);
        void summarize(std::filesystem::path const& campaign_path, std::string_view dataset);
    }

    template <class Simulation_>
    struct Campaign final : campaign::Base
    {
        std::vector<typename Simulation_::Setup> setups;
        simulation::PlanFactory<Simulation_> analysis_plan;

        std::size_t setup_count() const override { return setups.size(); }

        std::string_view setup_name(std::size_t index) const override
        {
            return setups[index].name;
        }

        std::pair<std::string, std::string>
            observer_settings(std::filesystem::path const& path) const override
        {
            auto plan = analysis_plan(path);
            return {plan.output_resolution(), plan.settings()};
        }

        void run_sample(std::size_t index, simulation::Seed const& sample_seed,
            std::filesystem::path const& path, lattice::GeometryCache& geometry_cache) const override
        {
            auto setup = setups[index];
            setup.seed = sample_seed;
            auto plan = analysis_plan(path);
            if constexpr (requires { setup.prepare_geometry(plan); })
                setup.prepare_geometry(plan);
            Simulation_ simulation{setup, &geometry_cache};
            simulation.run(plan);
        }
    };
}

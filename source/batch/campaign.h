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
        struct ObserverSettings
        {
            std::string resolution;
            std::string settings;
            lattice::geometry::Storage storage;
        };

        struct Base
        {
            std::string name{};
            std::string seed{};
            std::size_t replicate_count{ 1 };
            Postprocessor postprocessor;

            virtual ~Base() = default;

            virtual std::size_t setup_count() const = 0;
            virtual std::string_view setup_name(std::size_t index) const = 0;
            virtual simulation::Policy setup_policy(std::size_t index) const = 0;
            virtual ObserverSettings
                observer_settings(std::filesystem::path const& path) const = 0;
            virtual lattice::SharedGeometry create_geometry(std::size_t index,
                lattice::geometry::Storage observer_storage) const = 0;
            virtual void run_sample(std::size_t index, simulation::Seed const& sample_seed,
                std::filesystem::path const& path, lattice::SharedGeometry geometry) const = 0;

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

        simulation::Policy setup_policy(std::size_t index) const override { return setups[index].policy; }

        campaign::ObserverSettings
            observer_settings(std::filesystem::path const& path) const override
        {
            auto plan = analysis_plan(path);
            return { plan.output_resolution(), plan.settings(), plan.geometry_storage() };
        }

        lattice::SharedGeometry create_geometry(std::size_t index,
            lattice::geometry::Storage observer_storage) const override
        {
            return setups[index].create_geometry(observer_storage);
        }

        void run_sample(std::size_t index, simulation::Seed const& sample_seed,
            std::filesystem::path const& path, lattice::SharedGeometry geometry) const override
        {
            auto setup = setups[index];
            setup.seed = sample_seed;
            auto plan = analysis_plan(path);
            Simulation_ simulation{ setup, std::move(geometry) };
            simulation.run(plan);
        }
    };
}

#pragma once
#include "types.h"
#include "simulation/analysis_plan.h"

#include <cstddef>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace batch
{
    struct CampaignParameters
    {
        std::string name{};
        std::string seed{};
        std::size_t replicate_count{ 1 };
        Postprocessor postprocessor;
    };

    template <class Simulation_>
    struct Campaign
    {
        CampaignParameters parameters;
        std::vector<typename Simulation_::Setup> setups;
        simulation::PlanFactory<Simulation_> analysis_plan;

        constexpr std::size_t sample_count() const { return setups.size() * parameters.replicate_count; }
    };

    namespace campaign
    {
        void aggregate(std::filesystem::path const& campaign_path);
        void merge(std::filesystem::path const& campaign_path, std::string_view dataset);
        void summarize(std::filesystem::path const& campaign_path, std::string_view dataset);
    }
}

#pragma once
#include "types.h"
#include "simulation/setup.h"
#include "kmc/types.h"

#include <cstddef>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace batch
{
    template <class ModelT>
    struct Campaign
    {
        std::string name{};
        std::string seed{};
        std::size_t replicate_count{ 1 };
        std::vector<simulation::Setup<ModelT>> setups;
        kmc::PlanFactory<ModelT> analysis_plan;
        Postprocessor postprocessor;

        constexpr std::size_t sample_count() const { return setups.size() * replicate_count; }
    };

    namespace campaign
    {
        void aggregate(std::filesystem::path const& campaign_path);
        void merge(std::filesystem::path const& campaign_path, std::string_view dataset);
        void summarize(std::filesystem::path const& campaign_path, std::string_view dataset);
    }
}

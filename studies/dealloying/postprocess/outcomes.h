#pragma once
#include <filesystem>

namespace studies::dealloying::postprocess
{
    void summarize_regimes(std::filesystem::path const& campaignPath);
    void summarize_surface(std::filesystem::path const& campaignPath);
    void summarize_surface_excess(std::filesystem::path const& campaignPath);
    void process_pore_growth(std::filesystem::path const& path);
    void process_amplitude_profiles(std::filesystem::path const& campaignPath);
}

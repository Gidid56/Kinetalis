#pragma once
#include <filesystem>

namespace studies::dealloying::campaigns::mechanism::postprocess
{
    void generate_amplitude_profiles(std::filesystem::path const& campaign_path,
                                            double bin_width = 0.01);
    void process_amplitude_profiles(std::filesystem::path const& campaignPath);
}

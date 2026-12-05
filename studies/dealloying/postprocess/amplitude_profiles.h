#pragma once
#include <filesystem>

namespace studies::dealloying::postprocess
{
    void generate_amplitude_profiles(std::filesystem::path const& campaign_path,
                                            double bin_width = 0.01);
}

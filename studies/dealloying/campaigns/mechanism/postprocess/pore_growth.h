#pragma once
#include <filesystem>

namespace studies::dealloying::campaigns::mechanism::postprocess
{
    void generate_pore_growth(std::filesystem::path const& campaign_path,
                                     double spacing = 0.1);
    void process_pore_growth(std::filesystem::path const& path);
}

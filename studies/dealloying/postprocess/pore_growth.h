#pragma once
#include <filesystem>

namespace studies::dealloying::postprocess
{
    void generate_pore_growth(std::filesystem::path const& campaign_path,
                                     double spacing = 0.1);
}

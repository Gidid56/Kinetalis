#pragma once
#include <filesystem>

namespace study::dealloying::project::mechanism::postprocess
{
    void generate_pore_growth(std::filesystem::path const& campaign_path,
                                     double spacing = 0.1, bool detailed = false);
    void process_pore_growth(std::filesystem::path const& path);
}

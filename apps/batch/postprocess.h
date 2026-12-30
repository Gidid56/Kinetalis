#pragma once
#include "../options.h"
#include <fstream>
#include <optional>
#include <string>

namespace cli
{
    namespace detail
    {
        inline std::optional<std::size_t> run_number(std::string_view folder, std::string_view name)
        {
            if (folder == name) return 1;
            if (!folder.starts_with(name)) return {};
            folder.remove_prefix(name.size());
            if (!folder.starts_with(" (") || !folder.ends_with(')')) return {};
            folder.remove_prefix(2);
            folder.remove_suffix(1);
            if (folder.empty() || folder.front() == '0') return {};
            std::size_t number{};
            const auto end = folder.data() + folder.size();
            const auto [ptr, error] = std::from_chars(folder.data(), end, number);
            if (error != std::errc{} || ptr != end || number < 2) return {};
            return number;
        }

        inline bool saved_campaign(std::filesystem::path const& path)
        {
            return std::filesystem::is_regular_file(path / "campaign.txt") &&
                std::filesystem::is_directory(path / "setups");
        }

        inline bool completed_campaign(std::filesystem::path const& path)
        {
            if (!saved_campaign(path)) return false;
            std::ifstream metadata{path / "campaign.txt"};
            bool completed{}, no_failures{};
            for (std::string line; std::getline(metadata, line);)
            {
                if (line.ends_with('\r')) line.pop_back();
                constexpr std::string_view prefix{"completed_samples = "};
                if (line.starts_with(prefix))
                {
                    std::size_t count{};
                    const auto end = line.data() + line.size();
                    const auto [ptr, error] = std::from_chars(line.data() + prefix.size(), end, count);
                    completed = error == std::errc{} && ptr == end && count > 0;
                }
                else if (line.starts_with("failed_samples = "))
                    no_failures = line == "failed_samples = 0";
            }
            return completed && no_failures;
        }
    }

    inline std::filesystem::path resolve_postprocess_path(Options const& options, std::string_view name)
    {
        namespace fs = std::filesystem;
        if (!options.postprocess_path.empty())
        {
            const auto path = fs::absolute(options.postprocess_path);
            if (!detail::saved_campaign(path))
                throw std::invalid_argument{std::format("Not a saved campaign directory: {}", path.string())};
            return path;
        }

        // Match the exact naming scheme used by Runner and create_unique_directory.
        if (name.empty()) name = "campaign";
        const auto root = fs::absolute(options.results);
        fs::path latest;
        fs::file_time_type latest_time{};
        std::size_t latest_number{};
        if (fs::is_directory(root))
            for (auto const& entry : fs::directory_iterator(root))
            {
                const auto number = detail::run_number(entry.path().filename().string(), name);
                if (!number || !entry.is_directory() || !detail::completed_campaign(entry.path()))
                    continue;
                const auto time = fs::last_write_time(entry.path() / "campaign.txt");
                if (latest.empty() || time > latest_time || (time == latest_time && *number > latest_number))
                {
                    latest = entry.path();
                    latest_time = time;
                    latest_number = *number;
                }
            }

        if (latest.empty())
            throw std::invalid_argument{std::format(
                "No successfully completed campaign '{}' found in {}. Use --postprocess PATH to select a directory explicitly.",
                name, root.string())};
        return latest;
    }
}

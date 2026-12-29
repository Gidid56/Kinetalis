#pragma once

#include <cmath>
#include <filesystem>
#include <format>
#include <fstream>
#include <iterator>
#include <numbers>
#include <regex>
#include <stdexcept>
#include <string>
#include <string_view>

namespace study::dealloying::project::mechanism::postprocess::detail
{
    inline double get_regex_double(std::string const& text, std::regex const& expression,
                                   std::string_view what)
    {
        std::smatch match;
        if (not std::regex_search(text, match, expression))
            throw std::runtime_error(std::format("Cannot read {} from sample metadata", what));
        return std::stod(match[1].str());
    }

    inline std::string load_text(std::filesystem::path const& path)
    {
        std::ifstream input(path);
        if (not input)
            throw std::runtime_error(std::format("Cannot open '{}'", path.string()));
        return { std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>() };
    }

    struct LatticeMetadata
    {
        double volume_nm3{};
        double dnn_nm{};
    };

    inline LatticeMetadata lattice_metadata(std::filesystem::path const& sample_path)
    {
        const auto geometry_path{ sample_path / "geometry.txt" };
        const bool modern{ std::filesystem::exists(geometry_path) };
        auto const text = load_text(modern ? geometry_path : sample_path / "lattice.txt");
        auto const sites = get_regex_double(text, modern
            ? std::regex(R"(Site count\s*=\s*(\d+))")
            : std::regex(R"((\d+)\s+sites\b)"), "site count");
        auto const dnn = get_regex_double(
            text, std::regex(R"((?:Next neighbor|Nearest[- ]neighbor) distance\s*(?:=\s*)?([\d.eE+-]+)\s+nm)"),
            "nearest-neighbor distance");
        if (not std::isfinite(sites) or not std::isfinite(dnn) or sites <= 0 or dnn <= 0)
            throw std::runtime_error("Invalid lattice geometry");
        // FCC: a = sqrt(2) * d_nn, V_site = a^3 / 4 = d_nn^3/sqrt(2).
        return { sites * dnn * dnn * dnn / std::sqrt(2.0), dnn };
    }

    struct PoreGeometry
    {
        double fraction{}, correlation_length{}, volume{}, rv{}, ra{}, excess{}, area{}, dnn{};
    };

    inline PoreGeometry pore_geometry(LatticeMetadata const& lattice,
                                      double fraction, double correlation_length)
    {
        const auto volume{ lattice.volume_nm3 * fraction };
        const auto rv{ std::cbrt(3.0 * volume / (4.0 * std::numbers::pi)) };
        const auto ra{ 0.75 * correlation_length };
        return { fraction, correlation_length, volume, rv, ra, rv / ra - 1.0,
            3.0 * volume / ra, lattice.dnn_nm };
    }
}

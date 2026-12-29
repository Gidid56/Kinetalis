#pragma once
#include "lattice/specification.h"
#include "physics/format.h"
#include <format>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace campaign_browser
{
    using Parameters = std::vector<std::pair<std::string, std::string>>;

    // Model settings already contain formatted quantities for batch output.
    // Split the display text into rows without interpreting physical values.
    inline Parameters settings_rows(std::string_view settings)
    {
        Parameters rows;
        while (!settings.empty())
        {
            const auto end = settings.find('\n');
            auto line = settings.substr(0, end);
            const auto separator = line.find(" = ");
            if (separator != std::string_view::npos)
            {
                auto label = line.substr(0, separator);
                if (label == "Potential") label = "Applied potential";
                rows.emplace_back(label, line.substr(separator + 3));
            }
            else if (!line.empty())
                rows.emplace_back("Settings", line);
            if (end == std::string_view::npos) break;
            settings.remove_prefix(end + 1);
        }
        return rows;
    }

    inline Parameters setup_parameters(auto const& setup)
    {
        Parameters rows;
        if constexpr (requires { setup.model.settings(); })
            rows = settings_rows(setup.model.settings());
        if (!setup.geometry) return rows;
        auto const& geometry = *setup.geometry;
        if (auto lengths = std::get_if<lattice::Parameters>(&geometry.scale))
            rows.emplace_back("Requested size", std::format("{:nm;.6g} x {:nm;.6g} x {:nm;.6g}",
                lengths->x(), lengths->y(), lengths->z()));
        else
        {
            auto const& cells = std::get<math::Vector<3>>(geometry.scale);
            rows.emplace_back("Cell counts", std::format("{} x {} x {}", cells.x(), cells.y(), cells.z()));
        }
        auto const& axis = geometry.orientation;
        rows.emplace_back("Orientation", std::format("({} {} {})", axis.x(), axis.y(), axis.z()));
        rows.emplace_back("Neighbor cutoff", std::format("{:pm;.6g}", geometry.neighbor_cutoff));
        return rows;
    }
}

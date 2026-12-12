#pragma once
#include "microstate/concepts.h"
#include "utility/file.h"
#include <cstddef>
#include <format>
#include <optional>
#include <string>

namespace microstate::format
{
    struct XYZ
    {
        static constexpr auto file_type{utility::file::Type::xyz};

        bool save_bulk{};
        std::size_t precision{6};

        std::string settings() const
        {
            return std::format("save_bulk = {}\nprecision = {}", save_bulk, precision);
        }

        std::string serialize(IsAtomicMicrostate auto const& state) const
        {
            return state.to_xyz_file(save_bulk, precision);
        }

        // Always retain a full terminal state if regular snapshots omit bulk.
        std::optional<std::string> serialize_final(IsAtomicMicrostate auto const& state) const
        {
            if (save_bulk) return std::nullopt;
            return state.to_xyz_file(true, precision);
        }
    };
}

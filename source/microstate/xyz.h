#pragma once
#include "lattice/types.h"
#include <cstddef>
#include <string>
#include <string_view>

namespace microstate::xyz
{
    // Append the cell and property metadata to an Extended XYZ frame.
    void append_header(std::string& text, lattice::Geometry const& geometry,
        std::size_t count, std::string_view properties, std::string_view label,
        std::size_t precision);
}

#pragma once

namespace viewer::rendering
{
    struct Slice
    {
        int axis{-1}; // disabled
        float minimum{}, maximum{};

        bool enabled() const noexcept { return axis >= 0; }
    };
}

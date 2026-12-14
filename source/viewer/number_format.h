#pragma once
#include <string>
#include <string_view>

namespace viewer::ui
{
    // Group the integer part of a leading numeric property value. Preserve
    // observer-provided precision, scientific notation, units and other text.
    inline std::string group_number(std::string_view value)
    {
        const std::size_t first = not value.empty() and (value.front() == '-' or value.front() == '+') ? 1 : 0;
        auto end = first;
        while (end < value.size() and value[end] >= '0' and value[end] <= '9')
            ++end;
        std::string result{ value };
        if (end - first <= 3)
            return result;
        if (end < value.size() and value[end] != '.' and value[end] != ' ' and value[end] != '\t')
            return result;
        for (auto pos{ end }; pos - first > 3;)
        {
            pos -= 3;
            result.insert(pos, 1, ',');
        }
        return result;
    }
}

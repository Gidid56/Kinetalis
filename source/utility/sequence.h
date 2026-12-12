#pragma once
#include <concepts>
#include <limits>
#include <stdexcept>
#include <utility>
#include <vector>

namespace sequence
{
    template <class Value_, class Increment_ = Value_>
    requires (not std::integral<Value_> or std::integral<Increment_>)
    constexpr auto linear(Value_ begin, Value_ end, Increment_ step_width)
    {
        if (end < begin)
            throw std::invalid_argument{ "Sequence end precedes begin." };

        std::vector<Value_> steps;

        if (not(begin < end))
        {
            steps.emplace_back(end);
            return steps;
        }

        if (not(Increment_{} < step_width))
            throw std::invalid_argument{ "Linear step width must be positive." };

        // Preserve the checked integral path, including mixed integer inputs.
        const auto increment = [&] {
            if constexpr (std::integral<Value_>)
            {
                if constexpr (not std::same_as<Value_, Increment_>)
                    if (not std::in_range<Value_>(step_width))
                        throw std::out_of_range{ "Linear step width exceeds the endpoint type." };
                return static_cast<Value_>(step_width);
            }
            else
                return step_width;
        }();

        for (Value_ step{ begin }; step < end;)
        {
            steps.emplace_back(step);

            if constexpr (std::integral<Value_>)
                if (step > std::numeric_limits<Value_>::max() - increment)
                    break;

            const Value_ next{ static_cast<Value_>(step + increment) };

            if (not(step < next))
                throw std::overflow_error{ "Linear sequence does not progress." };

            if (not(next < end))
                break;
            step = next;
        }

        steps.emplace_back(end);
        return steps;
    }
}

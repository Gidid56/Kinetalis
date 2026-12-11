#pragma once
#include <concepts>
#include <limits>
#include <stdexcept>
#include <utility>
#include <vector>

namespace sequence
{
    template <class Type, class Increment = Type>
    requires (not std::integral<Type> or std::integral<Increment>)
    constexpr auto linear(Type begin, Type end, Increment step_width)
    {
        if (end < begin)
            throw std::invalid_argument{ "Sequence end precedes begin." };

        std::vector<Type> steps;

        if (not(begin < end))
        {
            steps.emplace_back(end);
            return steps;
        }

        if (not(Increment{} < step_width))
            throw std::invalid_argument{ "Linear step width must be positive." };

        // Preserve the checked integral path, including mixed integer inputs.
        const auto increment = [&] {
            if constexpr (std::integral<Type>)
            {
                if constexpr (not std::same_as<Type, Increment>)
                    if (not std::in_range<Type>(step_width))
                        throw std::out_of_range{ "Linear step width exceeds the endpoint type." };
                return static_cast<Type>(step_width);
            }
            else
                return step_width;
        }();

        for (Type step{ begin }; step < end;)
        {
            steps.emplace_back(step);

            if constexpr (std::integral<Type>)
                if (step > std::numeric_limits<Type>::max() - increment)
                    break;

            const Type next{ static_cast<Type>(step + increment) };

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

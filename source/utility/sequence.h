#pragma once
#include "math/functions.h"

#include <cmath>
#include <concepts>
#include <limits>
#include <stdexcept>
#include <utility>
#include <vector>

namespace sequence
{
    template <class Type>
    constexpr auto exponential(Type begin, Type end, std::floating_point auto step_factor)
    {
        if (end < begin)
            throw std::invalid_argument{ "Sequence end precedes begin." };

        std::vector<Type> steps;

        if (not(begin < end))
        {
            steps.emplace_back(end);
            return steps;
        }

        if (not(Type{} < begin))
            throw std::invalid_argument{ "Exponential sequence begin must be positive." };

        if (not std::isfinite(step_factor) or step_factor <= 1)
            throw std::invalid_argument{
                "Exponential step factor must be finite and greater than one."
            };

        for (Type step{ begin }; step < end;)
        {
            steps.emplace_back(step);

            const auto scaled{ step_factor * step };
            if (not(scaled < end))
                break;

            const Type next{ math::round<Type>(scaled) };

            if (not(step < next))
                throw std::domain_error{ "Exponential sequence does not progress." };

            step = next;
        }

        steps.emplace_back(end);
        return steps;
    }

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

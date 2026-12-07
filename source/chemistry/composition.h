#pragma once
#include "element.h"
#include "physics/quantities.h"
#include "physics/functions.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <initializer_list>
#include <limits>
#include <map>
#include <stdexcept>

namespace chemistry
{
    // Immutable site-occupation fractions. Unassigned sites are vacant.
    // Iteration visits only positive elemental fractions, never vacancies.
    class Composition
    {
    public:
        struct Component
        {
            Element element{};
            physics::Fraction fraction{};
        };

        Composition() = default;

        explicit Composition(Element element)
        {
            if (element != Element::none)
                components_.emplace(element, physics::Fraction{ 1.0 });
        }

        explicit Composition(std::initializer_list<Component> components)
        {
            for (auto const& [element, fraction] : components)
                add(element, fraction);
            validate_total();
        }

        [[nodiscard]] physics::Fraction fraction(Element element) const
        {
            if (element == Element::none)
                return vacancy_fraction();
            const auto it{ components_.find(element) };
            return it == components_.end() ? physics::Fraction{} : it->second;
        }

        [[nodiscard]] physics::Fraction solid_fraction() const
        {
            return sum().to<physics::Fraction>();
        }

        [[nodiscard]] physics::Fraction vacancy_fraction() const
        {
            return physics::complement(solid_fraction());
        }

        auto begin() const noexcept { return components_.begin(); }
        auto end() const noexcept { return components_.end(); }
        bool empty() const noexcept { return components_.empty(); }
        auto size() const noexcept { return components_.size(); }

        [[nodiscard]] static Composition interpolate(
            Composition const& bottom, Composition const& top, physics::Fraction position)
        {
            position.validate();
            if (position == 0.0)
                return bottom;
            if (position == 1.0)
                return top;

            Composition result;
            for (auto const& [element, fraction] : bottom)
                result.add(element, physics::lerp(fraction, top.fraction(element), position));
            for (auto const& [element, fraction] : top)
                if (bottom.components_.find(element) == bottom.components_.end())
                    result.add(element, position * fraction);
            result.validate_total();
            return result;
        }

    private:
        physics::Ratio sum() const
        {
            physics::Ratio total{};
            for (auto const& [element, fraction] : components_)
                total += fraction;
            return total;
        }

        void add(Element element, physics::Fraction fraction)
        {
            if (element == Element::none)
                throw std::invalid_argument{ "Vacancies are implicit in a composition." };
            physics::validate_value<physics::Domain::unit_interval,
                physics::NumericalRange::finite, std::invalid_argument>(
                fraction.value(), "Element fractions must be finite and in [0, 1].");
            if (fraction == 0.0)
                return;

            auto it{ components_.try_emplace(element).first };
            // The private intermediate may exceed unity until validate_total().
            it->second = (it->second + fraction).to<physics::Fraction>();
        }

        void validate_total()
        {
            constexpr double tolerance{ 16 * std::numeric_limits<double>::epsilon() };
            const auto total{ sum() };
            if (not physics::isfinite(total) or total > 1.0 + tolerance)
                throw std::invalid_argument{ "Composition fractions exceed unity." };
            if (total <= 1.0)
                return;

            // Only correct a rounding overshoot; never normalize partial occupancy.
            for (auto& component : components_)
                component.second = (component.second / total).to<physics::Fraction>();
            auto largest{ std::ranges::max_element(components_, {}, [](auto const& component) {
                return component.second.value();
            }) };
            while (sum() > 1.0)
                largest->second = physics::Fraction{ std::nextafter(largest->second.value(), 0.0) };
        }

        std::map<Element, physics::Fraction> components_;
    };
}

template <>
struct std::formatter<chemistry::Composition>
{
    constexpr auto parse(std::format_parse_context& context)
    {
        auto iterator{ context.begin() };
        if (iterator != context.end() and *iterator != '}')
            throw std::format_error{ "Composition does not support format specifiers." };
        return iterator;
    }

    template <class FormatContext>
    auto format(chemistry::Composition const& composition, FormatContext& context) const
    {
        auto out{ context.out() };
        if (composition.empty())
            return std::format_to(out, "{}", symbol(chemistry::Element::none));

        for (auto const& [element, fraction] : composition)
        {
            out = std::format_to(out, "{}", symbol(element));
            if (fraction.value() != 1.0)
                out = std::format_to(out, "{}", fraction.value());
        }
        return out;
    }
};

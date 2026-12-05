#pragma once
#include "element.h"
#include "utility/ranges.h"

#include <cmath>
#include <type_traits>
#include <stdexcept>
#include <format>
#include <initializer_list>
#include <map>
#include <ranges>

namespace chemistry
{
    // Represents an elemental composition through finite non-negative real weights.
    // The weights may describe a stoichiometric formula or relative sampling
    // proportions, for example during random lattice filling. Element::none is
    // permitted and represents vacant or otherwise unoccupied lattice sites.
    // Equivalent ratios are not reduced automatically.
    //
    //
    class Composition
    {
    public:
        using Quantity = double;

        struct Component
        {
            Element element{};
            Quantity quantity{ 1 };

            Component() = default;
            template <class T> requires std::is_arithmetic_v<T>
            constexpr Component(Element element, T weight)
                : element{ element }, quantity{ static_cast<Quantity>(weight) } {}

            constexpr auto operator<=>(Component const&) const = default;
        };

        Composition() = default;

        explicit Composition(std::initializer_list<Element> elements)
        {
            for (auto element : elements)
                add({ element, 1 });
        }

        explicit Composition(std::initializer_list<Component> components)
        {
            for (auto const& [element, quantity] : components)
                add({ element, quantity });
        }

        Composition& operator+=(Composition const& other)
        {
            for (auto const& [element, quantity] : other.components_)
                add({ element, quantity });

            return *this;
        }

        Composition& operator+=(Component const& component)
        {
            add(component);
            return *this;
        }

        Composition& operator-=(Element element)
        {
            auto it{ components_.find(element) };
            if (it == components_.end() or it->second < 1)
                throw std::out_of_range{ "Composition contains less than one unit of element." };

            it->second -= 1;
            if (it->second == 0)
                components_.erase(it);
            return *this;
        }

        [[nodiscard]] Quantity quantity(Element element) const
        {
            const auto iterator{ components_.find(element) };

            return iterator == components_.end() ? Quantity{} : iterator->second;
        }

        [[nodiscard]] Quantity total_quantity() const
        {
            return utility::sum(components_ | std::views::values);
        }

        [[nodiscard]] auto fraction(Element element) const
        {
            const auto total{ total_quantity() };
            if (total == 0)
                throw std::domain_error{ "Empty composition has no fractions." };
            return quantity(element) / total;
        }

        auto begin() const noexcept { return components_.begin(); }
        auto end() const noexcept { return components_.end(); }
        bool empty() const noexcept { return components_.empty(); }
        auto size() const noexcept { return components_.size(); }

    private:
        void add(Component const& component)
        {
            if (not std::isfinite(component.quantity) or component.quantity < 0 or
                not std::isfinite(total_quantity() + component.quantity))
                throw std::invalid_argument{ "Composition weights and total must be finite and non-negative." };
            if (component.quantity == 0)
                return;

            components_[component.element] += component.quantity;
        }

        std::map<Element, Quantity> components_;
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

        for (auto const& [element, quantity] : composition)
        {
            out = std::format_to(out, "{}", symbol(element));

            if (quantity != 1)
                out = std::format_to(out, "{}", quantity);
        }

        return out;
    }
};

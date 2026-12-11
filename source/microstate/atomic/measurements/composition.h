#pragma once
#include "microstate/atomic/atomic.h"
#include "utility/enums.h"

#include <algorithm>
#include <span>
#include <limits>
#include <stdexcept>
#include <utility>
#include <vector>

namespace microstate::atomic::measurements
{
    template <microstate::IsAtomicMicrostate C>
    class Composition
    {
    public:
        using Element = chemistry::Element;

        void set_elements(std::vector<Element> elements) { elements_ = std::move(elements); }
        auto const& elements() const noexcept { return elements_; }
        auto const& counts() const noexcept { return counts_; }

        void initialize(C const& state)
        {
            counts_.fill(0);
            for (auto site : state.sites())
                ++counts_[site.element()];
            if (elements_.empty())
                for (auto element : magic_enum::enum_values<Element>())
                    if (element != Element::none and counts_[element] != 0)
                        elements_.push_back(element);
        }

        void remove(C const& state, std::span<lattice::Index const> sites)
        {
            for (auto index : sites)
                --counts_[state.element(index)];
        }

        void add(C const& state, std::span<lattice::Index const> sites)
        {
            for (auto index : sites)
                ++counts_[state.element(index)];
        }

        double fraction(Element element, std::size_t site_count) const
        {
            const auto occupied{ site_count - counts_[Element::none] };
            return occupied == 0 ? std::numeric_limits<double>::quiet_NaN()
                : static_cast<double>(counts_[element]) / occupied;
        }

    private:
        std::vector<Element> elements_;
        enums::array<Element, std::size_t> counts_{};
    };
}

#pragma once
#include "types.h"
#include <iterator>
#include <ranges>
#include <span>

namespace lattice
{
    // Explicit indices use a zero base. Implicit offsets use unsigned modular
    // arithmetic: source + offset recovers the valid 32-bit target index.
    class NeighborRange : public std::ranges::view_interface<NeighborRange>
    {
        std::span<Index const> offsets_;
        Index source_{};

    public:
        NeighborRange() = default;
        explicit NeighborRange(std::span<Index const> indices) : offsets_{indices} {}
        NeighborRange(Index source, std::span<Index const> offsets)
            : offsets_{offsets}, source_{source} {}

        std::size_t size() const noexcept { return offsets_.size(); }
        Index operator[](std::size_t i) const noexcept { return source_ + offsets_[i]; }

        class Iterator
        {
            Index const* offset_{};
            Index source_{};

        public:
            using value_type = Index;
            using difference_type = std::ptrdiff_t;
            using iterator_concept = std::forward_iterator_tag;
            using iterator_category = std::forward_iterator_tag;

            Iterator() = default;
            Iterator(Index const* offset, Index source) : offset_{offset}, source_{source} {}
            Index operator*() const noexcept { return source_ + *offset_; }
            Iterator& operator++() noexcept { ++offset_; return *this; }
            Iterator operator++(int) noexcept { auto old{*this}; ++*this; return old; }
            bool operator==(Iterator const&) const = default;
        };

        Iterator begin() const noexcept { return {offsets_.data(), source_}; }
        Iterator end() const noexcept { return {offsets_.empty() ? offsets_.data() :
            offsets_.data() + offsets_.size(), source_}; }
    };
}

template <>
inline constexpr bool std::ranges::enable_borrowed_range<lattice::NeighborRange> = true;

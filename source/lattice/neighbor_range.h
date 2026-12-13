#pragma once
#include "types.h"
#include <iterator>
#include <ranges>
#include <span>

namespace lattice
{
    // Non-owning view: either stored indices or signed offsets from a source.
    class NeighborRange : public std::ranges::view_interface<NeighborRange>
    {
        std::span<Index const> indices_;
        std::span<std::int64_t const> offsets_;
        Index source_{};

    public:
        NeighborRange() = default;
        explicit NeighborRange(std::span<Index const> indices) : indices_{indices} {}
        NeighborRange(Index source, std::span<std::int64_t const> offsets)
            : offsets_{offsets}, source_{source} {}

        std::size_t size() const noexcept { return indices_.size() + offsets_.size(); }
        Index operator[](std::size_t i) const noexcept
        {
            return indices_.empty() ? static_cast<Index>(static_cast<std::int64_t>(source_) + offsets_[i]) : indices_[i];
        }

        class Iterator
        {
            Index const* indices_{};
            std::int64_t const* offsets_{};
            Index source_{};
            std::size_t index_{};

        public:
            using value_type = Index;
            using difference_type = std::ptrdiff_t;
            using iterator_concept = std::forward_iterator_tag;
            using iterator_category = std::forward_iterator_tag;

            Iterator() = default;
            Iterator(Index const* indices, std::int64_t const* offsets, Index source, std::size_t index)
                : indices_{indices}, offsets_{offsets}, source_{source}, index_{index} {}
            Index operator*() const noexcept
            {
                return indices_ ? indices_[index_] :
                    static_cast<Index>(static_cast<std::int64_t>(source_) + offsets_[index_]);
            }
            Iterator& operator++() noexcept { ++index_; return *this; }
            Iterator operator++(int) noexcept { auto old{*this}; ++*this; return old; }
            bool operator==(Iterator const&) const = default;
        };

        Iterator begin() const noexcept { return {indices_.data(), offsets_.data(), source_, 0}; }
        Iterator end() const noexcept { return {indices_.data(), offsets_.data(), source_, size()}; }
    };
}

template <>
inline constexpr bool std::ranges::enable_borrowed_range<lattice::NeighborRange> = true;

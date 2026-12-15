#pragma once
#include "types.h"
#include <compare>
#include <iterator>
#include <ranges>

namespace lattice
{
    namespace detail
    {
        // Keep range differences native-sized: integer iota_view can widen them
        // to an implementation-specific integer type (e.g. MSVC's _Signed128).
        struct SiteIndexIterator
        {
            using value_type = Index;
            using difference_type = std::ptrdiff_t;
            using iterator_concept = std::random_access_iterator_tag;
            using iterator_category = std::input_iterator_tag;

            difference_type position{};

            constexpr Index operator*() const noexcept { return static_cast<Index>(position); }
            constexpr Index operator[](difference_type offset) const noexcept { return *(*this + offset); }
            constexpr SiteIndexIterator& operator++() noexcept { ++position; return *this; }
            constexpr SiteIndexIterator operator++(int) noexcept { auto old{ *this }; ++*this; return old; }
            constexpr SiteIndexIterator& operator--() noexcept { --position; return *this; }
            constexpr SiteIndexIterator operator--(int) noexcept { auto old{ *this }; --*this; return old; }
            constexpr SiteIndexIterator& operator+=(difference_type offset) noexcept { position += offset; return *this; }
            constexpr SiteIndexIterator& operator-=(difference_type offset) noexcept { position -= offset; return *this; }
            friend constexpr SiteIndexIterator operator+(SiteIndexIterator iterator, difference_type offset) noexcept { return iterator += offset; }
            friend constexpr SiteIndexIterator operator+(difference_type offset, SiteIndexIterator iterator) noexcept { return iterator += offset; }
            friend constexpr SiteIndexIterator operator-(SiteIndexIterator iterator, difference_type offset) noexcept { return iterator -= offset; }
            friend constexpr difference_type operator-(SiteIndexIterator lhs, SiteIndexIterator rhs) noexcept { return lhs.position - rhs.position; }
            constexpr auto operator<=>(SiteIndexIterator const&) const noexcept = default;
        };
    }

    // Precondition: count fits in std::ptrdiff_t.
    constexpr auto site_indices(Index count) noexcept
    {
        return std::ranges::subrange{detail::SiteIndexIterator{},
            detail::SiteIndexIterator{ static_cast<std::ptrdiff_t>(count) }};
    }
}


// A non-owning view of a permanent geometry site.
class lattice::Site
{
public:
    Index index() const noexcept { return index_; }
    Position const& position() const;
    Index basis_index() const;
    NeighborRange neighbors() const;

private:
    friend class Geometry;
    Site(Geometry const& geometry, Index index) noexcept
        : geometry_{ &geometry }, index_{ index } {}

    Geometry const* geometry_;
    Index index_;
};

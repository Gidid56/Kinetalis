#pragma once
#include "types.h"
#include <compare>
#include <iterator>
#include <ranges>

namespace lattice
{
    namespace detail
    {
        // Geometry bounds guarantee that all site indices fit in ptrdiff_t.
        // Unlike integer iota_view, this iterator does not widen differences.
        struct SiteIndexIterator
        {
            using value_type = Index;
            using difference_type = std::ptrdiff_t;
            using iterator_concept = std::random_access_iterator_tag;
            using iterator_category = std::input_iterator_tag;

            difference_type position{};

            constexpr Index operator*() const noexcept { return static_cast<Index>(position); }
            constexpr Index operator[](difference_type n) const noexcept { return *(*this + n); }
            constexpr SiteIndexIterator& operator++() noexcept { ++position; return *this; }
            constexpr SiteIndexIterator operator++(int) noexcept { auto old{*this}; ++*this; return old; }
            constexpr SiteIndexIterator& operator--() noexcept { --position; return *this; }
            constexpr SiteIndexIterator operator--(int) noexcept { auto old{*this}; --*this; return old; }
            constexpr SiteIndexIterator& operator+=(difference_type n) noexcept { position += n; return *this; }
            constexpr SiteIndexIterator& operator-=(difference_type n) noexcept { position -= n; return *this; }
            friend constexpr SiteIndexIterator operator+(SiteIndexIterator i, difference_type n) noexcept { return i += n; }
            friend constexpr SiteIndexIterator operator+(difference_type n, SiteIndexIterator i) noexcept { return i += n; }
            friend constexpr SiteIndexIterator operator-(SiteIndexIterator i, difference_type n) noexcept { return i -= n; }
            friend constexpr difference_type operator-(SiteIndexIterator a, SiteIndexIterator b) noexcept { return a.position - b.position; }
            constexpr auto operator<=>(SiteIndexIterator const&) const noexcept = default;
        };
    }

    // Only used with validated geometry sizes.
    constexpr auto site_indices(std::size_t count) noexcept
    {
        return std::ranges::subrange{detail::SiteIndexIterator{},
            detail::SiteIndexIterator{static_cast<std::ptrdiff_t>(count)}};
    }
}


// A non-owning view of a permanent geometry site.
class lattice::Site
{
public:
    Index index() const noexcept { return index_; }
    Position const& position() const;
    Index basis_index() const;

private:
    friend class Geometry;
    Site(Geometry const& geometry, Index index) noexcept
        : geometry_{ &geometry }, index_{ index } {}

    Geometry const* geometry_;
    Index index_;
};

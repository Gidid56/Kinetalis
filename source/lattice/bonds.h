#pragma once
#include "geometry.h"
#include <ranges>

namespace lattice
{
    // Traverse each undirected bond once, in increasing site-index order.
    // Use inside a source-site loop to retain the source's local data.
    inline auto forward_neighbors(Geometry const& geometry, Index source)
    {
        return geometry.neighbors(source) |
            std::views::filter([source](Index target) { return target > source; });
    }
}

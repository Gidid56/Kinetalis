#pragma once
#include "geometry.h"
#include "utility/shared_cache.h"

namespace lattice
{
    using GeometryCache = utility::SharedCache<Geometry, Specification>;
}

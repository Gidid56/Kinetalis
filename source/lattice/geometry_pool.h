#pragma once
#include "specification.h"
#include <mutex>

namespace lattice
{
    // Local, thread-safe cache. Only configurations own the constructed geometries.
    class GeometryPool
    {
    public:
        SharedGeometry get(Specification const& specification)
        {
            std::scoped_lock lock{ mutex_ };
            for (auto& entry : entries_)
                if (entry.specification == specification)
                {
                    if (auto geometry{ entry.geometry.lock() })
                        return geometry;

                    auto geometry{ make_geometry(specification) };
                    entry.geometry = geometry;
                    return geometry;
                }

            auto geometry{ make_geometry(specification) };
            entries_.push_back({ specification, geometry });
            return geometry;
        }

    private:
        struct Entry
        {
            Specification specification;
            std::weak_ptr<Geometry const> geometry;
        };

        std::mutex mutex_;
        std::vector<Entry> entries_;
    };
}

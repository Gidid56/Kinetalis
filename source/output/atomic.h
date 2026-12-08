#pragma once
#include "configuration/atomic/atomic.h"
#include "kmc/simulation.h"
#include "writer.h"
#include <algorithm>
#include <vector>

namespace output
{
    // A compact list of sites whose local environment can change in an event.
    inline void affected_sites(std::vector<lattice::Index>& sites,
        lattice::Geometry const& geometry, kmc::event::Record const& record)
    {
        sites.clear();
        if (record.outcome != kmc::event::Outcome::accepted)
            return;
        for (auto index : record.sites())
        {
            sites.push_back(index);
            auto neighbors{ geometry.neighbors(index) };
            sites.insert(sites.end(), neighbors.begin(), neighbors.end());
        }
        std::ranges::sort(sites);
        sites.erase(std::unique(sites.begin(), sites.end()), sites.end());
    }
}

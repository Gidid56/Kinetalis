#pragma once
#include "viewer/types.h"
#include "types.h"

namespace viewer
{
    enum class Task
    {
        none,
        run,
        pause,
        replay
    };

    enum class ViewMode
    {
        none,
        elements,
        coordination,
        id,
        pristine,
    };

    struct SiteState
    {
        chemistry::Element element{};
        lattice::Coordination coordination{};
        lattice::Coordination max_neighbors{};
        bool pristine{}, highlighted{};

        bool is_bulk() const noexcept { return coordination == max_neighbors; }
    };
}
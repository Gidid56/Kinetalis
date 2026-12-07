#pragma once
#include "viewer/types.h"
#include "types.h"

namespace viewer
{
    enum class Task
    {
        None,
        Run,
        Pause,
        Replay
    };

    enum class ViewMode
    {
        None,
        Elements,
        Coordination,
        ID,
        Pristine,
    };

    struct SiteState
    {
        chemistry::Element element{};
        lattice::Coordination coordination{};
        lattice::Coordination maxNeighbors{};
        bool pristine{}, highlighted{};

        bool isBulk() const noexcept { return coordination == maxNeighbors; }
    };
}
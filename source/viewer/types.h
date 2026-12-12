#pragma once
#include <cstdint>
#include "lattice/types.h"

namespace viewer
{
    using lattice::Geometry;
    using ObjectId = std::uint32_t; // Zero denotes no selectable object.
    class Viewer;
    class GUI;
    class PhysicalView;
    class Replay;
    class Controller;
    class SessionInterface;
    template <class Simulation_> class Session;
    class ScientificHistory;
    class SampleBuffer;
    struct ScientificSample;
    struct Progress;

    namespace atomic
    {
        class Replay;
        class View;
        class Record;
    }

    enum class Task { none, run, pause, replay };

    template <class Microstate_> struct MicrostateVisualization;
    template <class Simulation_> struct SimulationVisualization;

    namespace scene
    {
        class Axes;
        class Frame;
    }
    namespace camera { class ArcBall; }
    namespace rendering { class SphereShaders; }
}

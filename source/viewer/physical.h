#pragma once
#include "core.h"
#include "types.h"
#include "lattice/geometry.h"
#include <functional>
#include <memory>
#include <vector>

namespace viewer
{
    // Rendering-thread interface. Physical implementations own their state
    // buffer, graphical primitives and model-specific inspection controls.
    class PhysicalView
    {
    public:
        virtual ~PhysicalView() = default;
        virtual Geometry const& geometry() const noexcept = 0;
        virtual void synchronize(Task) = 0;
        virtual void draw(Camera3D&, bool picking = false) = 0;
        virtual void select(ObjectId) {}
        virtual void clear_selection() {}
        virtual void show_export_controls(Task) {}
        virtual void show_controls() {}
        struct VisibilityControl
        {
            char const* label;
            bool* checked;
            std::function<void()> on_change{};
        };
        virtual std::vector<VisibilityControl> visibility_controls() { return {}; }
        virtual void show_inspection() {}
        virtual Replay* replay() noexcept { return nullptr; }
    };

    // A simulation may provide observables without a physical scene.
    template <class Simulation_>
    struct SimulationVisualization
    {
        struct Options {};
        static std::unique_ptr<PhysicalView> connect(Simulation_ const&, auto&, Options) { return {}; }
    };
}

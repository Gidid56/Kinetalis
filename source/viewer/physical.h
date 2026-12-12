#pragma once
#include "core.h"
#include "controller.h"
#include "lattice/geometry.h"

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
        virtual void show_properties(Task) {}
        virtual void show_controls() {}
        virtual void show_visibility_controls() {}
        virtual void show_inspection() {}
        virtual Replay* replay() noexcept { return nullptr; }
    };
}

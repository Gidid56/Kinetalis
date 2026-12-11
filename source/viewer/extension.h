#pragma once
#include "types.h"
#include "sample.h"
#include <span>
#include <string_view>
#include <vector>

namespace viewer
{
    // Optional extension of a reusable atomic viewer, owned by one loaded scene.
    // Collection executes on the simulation worker; all other UI and geometry
    // callbacks execute on the rendering thread. Collection must only write to
    // the supplied value-owned payloads, not the extension's GUI state.
    class Extension
    {
    public:
        virtual ~Extension() = default;

        virtual void collect(simulation::ObserverBase const&, gui::Status&, gui::Sample*) const {}
        virtual void synchronize(gui::Status const&, std::span<gui::Sample const>) {}
        virtual void show_status() const {} // Append rows to the observable status table.
        virtual void draw() const {}        // Append plots and panels to the Observables section.

        // Invoked when creating a simulation, before its worker starts.
        virtual bool moves_atom(std::string_view) const { return false; }

        // The displayed microstate is read only while paused. Append only
        // non-pickable hologram points; the existing atomic points are owned
        // by the renderer.
        virtual void append_holograms(Atomic const&, std::span<lattice::Index const>,
            std::vector<scene::Point>&) const {}
    };
}

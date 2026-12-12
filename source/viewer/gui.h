#pragma once
#include "viewer/core.h"
#include "scientific/history.h"

class viewer::GUI : public Magnum::ImGuiIntegration::Context
{
public:
    explicit GUI(Viewer&, ImGuiContext*);
    void draw();
    void reset();

    bool show_scene() const noexcept { return show_scene_; }
    bool show_frame() const noexcept { return show_frame_; }
    bool show_axes() const noexcept { return show_axes_; }

private:
    void show_simulation();
    void show_geometry(Geometry const&);
    void show_view();
    void show_observables();

    Viewer& viewer_;
    ScientificHistory history_;
    bool show_scene_{true}, show_frame_{true}, show_axes_{false};
};

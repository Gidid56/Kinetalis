#pragma once
#include <memory>
#include <chrono>
#include <thread>
#include "viewer/core.h"
#include "kmc/analysis_plan.h"
#include "kmc/setup.h"
#include "kmc/simulation.h"
#include "state.h"

class viewer::Viewer : public Magnum::Platform::Application
{
    static int argc;
    static char** argv;

public:
    explicit Viewer(const Arguments& = { argc, argv });
    ~Viewer();

    template <class ModelT>
    kmc::Simulation const& create_simulation(kmc::Setup<ModelT> const&, kmc::PlanFactory);

    void create_analysis_plan(kmc::PlanFactory);

    // The standalone lattice must outlive the Viewer or the next load.
    Viewer& load(Lattice&);
    Viewer& set_task(Task);
    Viewer& run() { return set_task(Task::run); }
    Viewer& align_camera_to(math::Vector<3> axis);

    auto& atoms() const { return *atoms_; }
    auto& bridge() const { return *visual_bridge_; }
    auto& gui() const { return *gui_; }

    Lattice const* lattice() const noexcept { return lattice_; }
    kmc::Simulation const* simulation() const noexcept { return simulation_.get(); }
    Trajectory const* trajectory() const noexcept { return trajectory_; }
    auto& analysis_plan() { return analysis_plan_; }

private:
    void reset_scene();
    void display_lattice(Lattice&);
    void stop_worker();
    void consume_control_request();

    void drawEvent() override;
    void viewportEvent(ViewportEvent&) override;
    void pointerPressEvent(PointerEvent&) override;
    void pointerMoveEvent(PointerMoveEvent&) override;
    void pointerReleaseEvent(PointerEvent&) override;
    void scrollEvent(ScrollEvent&) override;
    void keyPressEvent(KeyEvent&) override;
    void keyReleaseEvent(KeyEvent&) override;
    void textInputEvent(TextInputEvent&) override;

    void double_click_event(PointerEvent&);

    std::unique_ptr<scene::Atoms> atoms_;
    std::unique_ptr<scene::Axes> axes_;
    std::unique_ptr<scene::Frame> frame_;
    std::unique_ptr<camera::ArcBall> camera_;
    std::unique_ptr<GUI> gui_;

    std::chrono::steady_clock::time_point last_mouse_release_time_{};
    Vector2 last_mouse_click_position_{};
    Framebuffer index_buffer_;
    Renderbuffer color_buffer_, depth_buffer_;

    std::unique_ptr<kmc::Simulation> simulation_{};

    kmc::AnalysisPlan analysis_plan_;
    Bridge* visual_bridge_{};
    Trajectory* trajectory_{};

    std::jthread worker_;
    Lattice* lattice_{ nullptr };
};

template <class ModelT>
kmc::Simulation const&
viewer::Viewer::create_simulation(kmc::Setup<ModelT> const& setup, kmc::PlanFactory plan_factory)
{
    reset_scene();
    simulation_.reset();

    simulation_ = std::make_unique<kmc::RejectionTreeSimulation<ModelT>>(setup);
    create_analysis_plan(plan_factory);

    return *simulation_;
}

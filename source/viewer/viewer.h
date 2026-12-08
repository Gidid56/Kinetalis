#pragma once
#include <memory>
#include <chrono>
#include <thread>
#include <functional>
#include <print>
#include <type_traits>
#include "bridge.h"
#include "trajectory.h"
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
    kmc::Simulation const& create_simulation(kmc::Setup<ModelT> const&, std::type_identity_t<kmc::PlanFactory<ModelT>>);

    // The standalone configuration must outlive the Viewer or the next load.
    Viewer& load(Atomic const&);
    Viewer& set_task(Task);
    Viewer& run() { return set_task(Task::run); }
    Viewer& align_camera_to(math::Vector<3> axis);

    auto& atoms() const { return *atoms_; }
    auto& bridge() const { return *visual_bridge_; }
    auto& gui() const { return *gui_; }

    Geometry const* lattice() const noexcept { return lattice_; }
    kmc::Simulation const* simulation() const noexcept { return simulation_.get(); }
    Trajectory const* trajectory() const noexcept { return trajectory_; }

private:
    void reset_scene();
    void display_lattice(Geometry const&);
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

    std::function<void(std::stop_token)> run_session_;
    std::function<bool()> session_completed_;
    std::unique_ptr<Bridge> standalone_bridge_;
    Bridge* visual_bridge_{};
    Trajectory* trajectory_{};

    std::jthread worker_;
    Geometry const* lattice_{ nullptr };
};

template <class ModelT>
kmc::Simulation const&
viewer::Viewer::create_simulation(kmc::Setup<ModelT> const& setup, std::type_identity_t<kmc::PlanFactory<ModelT>> plan_factory)
{
    static_assert(std::same_as<typename ModelT::ConfigurationType, Atomic>);
    reset_scene();
    simulation_.reset();

    auto simulation{ std::make_unique<kmc::RejectionTreeSimulation<ModelT>>(setup) };
    auto* session{ simulation.get() };
    auto plan{ std::make_shared<kmc::AnalysisPlan<ModelT>>(plan_factory({})) };
    auto& crystal{ session->configuration() };

    std::vector<kmc::ProcessId> diffusion;
    session->model().processes().for_each([&](auto const&, kmc::SlotId, kmc::ProcessId id) {
        if (session->process_name(id) == "diffusion")
            diffusion.push_back(id);
    });

    trajectory_ = &plan->template add<Trajectory>(crystal);
    visual_bridge_ = &plan->template add<Bridge>(crystal,
        [p = plan.get()](gui::Status& status, gui::Sample* sample) {
            for (auto const& observer : *p)
            {
                status.set_data(*observer);
                if (sample)
                    sample->append_data(*observer);
            }
        }, std::move(diffusion));
    trajectory_->set_viewer_bridge(visual_bridge_);
    plan->set_resolution({ .min_snapshot_step = 100, .snapshot_scale_factor = 1.05 });

    run_session_ = [session, plan](std::stop_token token) { session->run(*plan, token); };
    session_completed_ = [plan] { return plan->status() == kmc::AnalysisPlan<ModelT>::Status::completed; };

    simulation_ = std::move(simulation);
    display_lattice(crystal.geometry());

    std::print(
        "\nCreated KMC simulation.\n\n{}\n{}\n{}\n",
        crystal,
        simulation_->kinetics_settings(),
        simulation_->rng());

    return *simulation_;
}

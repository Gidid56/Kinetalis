#pragma once
#include <memory>
#include <chrono>
#include <functional>
#include <type_traits>
#include <utility>
#include "core.h"
#include "physical.h"
#include "session.h"
#include "controller.h"

class viewer::Viewer : public Magnum::Platform::Application
{
    static int argc;
    static char** argv;

public:
    explicit Viewer(const Arguments& = { argc, argv });
    ~Viewer();

    Viewer& load(std::unique_ptr<PhysicalView>);
    template <class Microstate_>
    requires requires(Microstate_ const& state) { MicrostateVisualization<std::remove_cv_t<Microstate_>>::create(state); }
    Viewer& load(Microstate_& state)
    {
        return load(MicrostateVisualization<std::remove_cv_t<Microstate_>>::create(state));
    }

    // Replace a session between frames. Release the old lattice before
    // constructing its successor, including when the simulation type changes.
    template <class Simulation_, class Visualization_ = SimulationVisualization<Simulation_>>
    Viewer& load(typename Simulation_::Setup const& setup, simulation::PlanFactory<Simulation_> factory,
        typename Visualization_::Options options = {})
    {
        reset_scene();
        std::unique_ptr<PhysicalView> physical;
        auto session = std::make_unique<Session<Simulation_>>(setup, factory,
            [&](auto const& simulation, auto& plan) {
                physical = Visualization_::connect(simulation, plan, std::move(options));
            });
        install(std::move(session), std::move(physical));
        return *this;
    }

    Viewer& set(Task task) { controller_.set(task); return *this; }
    Viewer& run() { return set(Task::run); }
    Viewer& align_camera_to(math::Vector<3> axis);

    PhysicalView* physical() const noexcept { return physical_.get(); }
    SessionInterface* session() const noexcept { return session_.get(); }
    Controller& controller() noexcept { return controller_; }
    Geometry const* geometry() const noexcept { return physical_ ? &physical_->geometry() : nullptr; }

protected:
    // Draw application controls inside the left panel. Apply scene changes
    // only at the next frame boundary, outside ImGui and its borrowed views.
    virtual void draw_controls() {}
    virtual void before_frame() {}

private:
    friend class GUI;
    void install(std::unique_ptr<SessionInterface>, std::unique_ptr<PhysicalView>);
    void reset_scene();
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

    std::unique_ptr<SessionInterface> session_;
    std::unique_ptr<PhysicalView> physical_;
    Controller controller_;
    std::unique_ptr<scene::Axes> axes_;
    std::unique_ptr<scene::Frame> frame_;
    std::unique_ptr<camera::ArcBall> camera_;
    std::unique_ptr<GUI> gui_;
    std::chrono::steady_clock::time_point last_mouse_release_time_{};
    Vector2 last_mouse_click_position_{};
    Framebuffer index_buffer_;
    Renderbuffer color_buffer_, depth_buffer_;
};

namespace viewer
{
    // A typed entry point for a study; the window itself remains simulation-independent.
    template <class Simulation_, class Visualization_>
    class Application final : public Viewer
    {
    public:
        using Setup = typename Simulation_::Setup;
        using Options = typename Visualization_::Options;

        Application(Setup const& setup, simulation::PlanFactory<Simulation_> factory,
            Options options = {})
            : Viewer{}
        {
            load<Simulation_, Visualization_>(setup, std::move(factory), std::move(options));
        }
    };

    // A plan factory function identifies the simulation through its return type.
    // The setup and visualization options are checked after deduction.
    template <class Simulation_>
    Application(typename Simulation_::Setup const&,
        simulation::AnalysisPlan<Simulation_> (*)(std::filesystem::path const&),
        typename SimulationVisualization<Simulation_>::Options = {})
        -> Application<Simulation_>;

}

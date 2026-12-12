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
    explicit Viewer(const Arguments& = {argc, argv});
    ~Viewer();

    // A session without physical visualization still publishes scientific observations.
    template <class Simulation_>
    Viewer& create(typename Simulation_::Setup const& setup,
        std::type_identity_t<simulation::PlanFactory<Simulation_>> factory)
    {
        reset_scene();
        auto session = std::make_unique<Session<Simulation_>>(setup, factory);
        session->prepare();
        install(std::move(session), {});
        return *this;
    }

    template <class Simulation_, class Visualization_ = SimulationVisualization<Simulation_>>
    Viewer& create(typename Simulation_::Setup const& setup,
        std::type_identity_t<simulation::PlanFactory<Simulation_>> factory,
        typename Visualization_::Options options)
    {
        reset_scene();
        auto session = std::make_unique<Session<Simulation_>>(setup, factory);
        auto physical = session->prepare([&](auto const& simulation, auto& plan) {
            return Visualization_::connect(simulation, plan, std::move(options));
        });
        install(std::move(session), std::move(physical));
        return *this;
    }

    Viewer& load(std::unique_ptr<PhysicalView>);
    template <class Microstate_>
    requires requires(Microstate_ const& state) { MicrostateVisualization<std::remove_cv_t<Microstate_>>::create(state); }
    Viewer& load(Microstate_& state)
    {
        return load(MicrostateVisualization<std::remove_cv_t<Microstate_>>::create(state));
    }

    Viewer& set_task(Task task) { controller_.set_task(task); return *this; }
    Viewer& run() { return set_task(Task::run); }
    Viewer& align_camera_to(math::Vector<3> axis);

    PhysicalView* physical() const noexcept { return physical_.get(); }
    SessionInterface* session() const noexcept { return session_.get(); }
    Controller& controller() noexcept { return controller_; }
    Geometry const* geometry() const noexcept { return physical_ ? &physical_->geometry() : nullptr; }

private:
    void reset_scene();
    void install(std::unique_ptr<SessionInterface>, std::unique_ptr<PhysicalView>);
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
        using Viewer::Viewer;
        using Setup = typename Simulation_::Setup;
        using Options = typename Visualization_::Options;

        Application& create(Setup const& setup, simulation::PlanFactory<Simulation_> factory)
        {
            Viewer::create<Simulation_>(setup, std::move(factory));
            return *this;
        }

        Application& create(Setup const& setup, simulation::PlanFactory<Simulation_> factory,
            Options options)
        {
            Viewer::create<Simulation_, Visualization_>(setup, std::move(factory), std::move(options));
            return *this;
        }
    };
}

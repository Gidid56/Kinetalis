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

namespace viewer
{
    // Unregistered simulation types can still be inspected through scientific plots.
    template <class Simulation_>
    struct SimulationVisualization
    {
        static std::unique_ptr<PhysicalView> connect(Session<Simulation_>&) { return {}; }
    };
}

class viewer::Viewer : public Magnum::Platform::Application
{
    static int argc;
    static char** argv;

public:
    explicit Viewer(const Arguments& = {argc, argv});
    ~Viewer();

    template <class Simulation_, class Bind_>
    Simulation_ const& create(typename Simulation_::Setup const& setup,
        std::type_identity_t<simulation::PlanFactory<Simulation_>> factory, Bind_&& bind)
    {
        reset_scene();
        auto session = std::make_unique<Session<Simulation_>>(setup, factory);
        auto physical = std::invoke(std::forward<Bind_>(bind), *session);
        session->prepare();
        auto const& simulation = session->simulation();
        install(std::move(session), std::move(physical));
        return simulation;
    }

    template <class Simulation_>
    Simulation_ const& create(typename Simulation_::Setup const& setup,
        std::type_identity_t<simulation::PlanFactory<Simulation_>> factory)
    {
        return create<Simulation_>(setup, std::move(factory),
            [](auto& session) { return SimulationVisualization<Simulation_>::connect(session); });
    }

    Viewer& load(std::unique_ptr<PhysicalView>);
    template <class Microstate_>
    requires requires(Microstate_ const& state) { MicrostateVisualization<Microstate_>::create(state); }
    Viewer& load(Microstate_ const& state)
    {
        return load(MicrostateVisualization<Microstate_>::create(state));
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

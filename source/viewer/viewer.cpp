#include "pch.h"

#include "core.h"

#include "viewer.h"

#include "bridge.h"
#include "gui.h"
#include "lattice/lattice.h"
#include "scene/atoms.h"
#include "scene/axes.h"
#include "scene/camera.h"
#include "scene/frame.h"
#include "trajectory.h"

using lattice::Lattice;
using namespace physics::unit::literals;

int viewer::Viewer::argc{ 0 };
char** viewer::Viewer::argv{ nullptr };

using namespace viewer;
using namespace kmc;
using namespace Magnum::Math::Literals;
using namespace Magnum::GL;

Viewer::Viewer(const Arguments& arguments)
    : Magnum::Platform::Application{
          arguments,
          Configuration{}
              .setWindowFlags(Configuration::WindowFlag::Resizable)
              .setTitle("Kinetalis")
              .setSize({ 1440, 1080 }),
          GLConfiguration{}.addFlags(GLConfiguration::Flag::QuietLog)
          //.setSampleCount(16)
      },
      index_buffer_{ defaultFramebuffer.viewport() },
      frame_{ nullptr }
{
    ImGui::CreateContext();
    ImGui::StyleColorsDark();
    ImPlot::CreateContext();
    ImPlot::StyleColorsDark();

    constexpr auto font_file{ "resources/fonts/Inter Regular.ttf" };
    ImGui::GetIO().Fonts->AddFontFromFileTTF(font_file, 18.0f);

    auto size{ defaultFramebuffer.viewport().size() };
    color_buffer_.setStorage(RenderbufferFormat::RGBA8, size);
    depth_buffer_.setStorage(RenderbufferFormat::DepthComponent, size);

    index_buffer_.attachRenderbuffer(Framebuffer::ColorAttachment{ 0 }, color_buffer_)
        .attachRenderbuffer(Framebuffer::BufferAttachment::Depth, depth_buffer_)
        .mapForDraw({ { GenericGL3D::ColorOutput, Framebuffer::ColorAttachment{ 0 } } })
        .mapForRead(Framebuffer::ColorAttachment{ 0 });

    Renderer::enable(Renderer::Feature::Blending);
    Renderer::enable(Renderer::Feature::DepthTest);
    Renderer::enable(Renderer::Feature::ProgramPointSize);
    Renderer::setBlendFunction(
        Renderer::BlendFunction::SourceAlpha,
        Renderer::BlendFunction::OneMinusSourceAlpha);
    Renderer::setBlendEquation(Renderer::BlendEquation::Add, Renderer::BlendEquation::Add);

    /* Loop at 60 Hz max */
    setSwapInterval(1);
    setMinimalLoopPeriod(16.67_msec);

    camera_ = std::make_unique<camera::ArcBall>(
        Vector3::xAxis(),
        Vector3{},
        Vector3::zAxis(),
        30.0_degf,
        1.E-1f,
        1.E+3f,
        windowSize(),
        framebufferSize());

    axes_ = std::make_unique<scene::Axes>();
    gui_ = std::make_unique<GUI>(*this, ImGui::GetCurrentContext());
}

Viewer::~Viewer()
{
    reset_scene();
    simulation_.reset();
    gui_.reset();

    ImPlot::DestroyContext();
    ImGui::DestroyContext();
}

void viewer::Viewer::create_analysis_plan(kmc::PlanFactory plan_factory)
{
    if (not simulation_)
        throw std::logic_error{ "Cannot create a simulation analysis plan without a simulation." };

    reset_scene();
    analysis_plan_ = plan_factory({});

    auto& lattice{ simulation_->mutable_lattice() };

    trajectory_ = &analysis_plan_.add<Trajectory>(lattice);
    visual_bridge_ = &analysis_plan_.add<Bridge>(lattice, analysis_plan_);

    trajectory_->set_viewer_bridge(visual_bridge_);

    analysis_plan_.set_resolution({ .min_snapshot_step = 100, .snapshot_scale_factor = 1.05 });

    display_lattice(lattice);

    std::print(
        "\nCreated KMC simulation.\n\n{}\n{}\n{}\n",
        simulation_->lattice(),
        simulation_->kinetics_settings(),
        simulation_->rng());
}

Viewer& Viewer::load(Lattice& lattice)
{
    if (simulation_ and &lattice == &simulation_->lattice())
        throw std::invalid_argument{ "Standalone loading requires an externally owned lattice." };

    reset_scene();
    simulation_.reset();
    visual_bridge_ = &analysis_plan_.add<Bridge>(lattice, analysis_plan_);
    display_lattice(lattice);
    return *this;
}

void Viewer::reset_scene()
{
    stop_worker();

    // Destroy scene objects before releasing their lattice and bridge references.
    atoms_.reset();
    frame_.reset();
    lattice_ = nullptr;
    visual_bridge_ = nullptr;
    trajectory_ = nullptr;
    analysis_plan_ = {};
    last_mouse_release_time_ = {};
    last_mouse_click_position_ = {};
    gui_->reset();
}

void Viewer::display_lattice(Lattice& lattice)
{
    lattice_ = &lattice;

    align_camera_to(math::Vector<3>::unit_x());

    atoms_ = std::make_unique<scene::Atoms>(lattice, *visual_bridge_);
    frame_ = std::make_unique<scene::Frame>(lattice.shape());

    gui_->reset();
}

Viewer& Viewer::set_task(Task task)
{
    if (not simulation_ or not visual_bridge_)
        return *this;

    if (task == Task::pause)
    {
        stop_worker();
        visual_bridge_->publish_task(Task::pause);
        return *this;
    }

    if (task == visual_bridge_->task() and worker_.joinable())
    {
        return *this;
    }

    stop_worker();

    // A completed analysis session cannot be restarted; replay remains available.
    if (task == Task::run and analysis_plan_.status() == kmc::AnalysisPlan::Status::completed)
    {
        visual_bridge_->publish_task(Task::pause);
        return *this;
    }

    switch (task)
    {
        case Task::run: {
            auto* simulation{ simulation_.get() };

            visual_bridge_->publish_task(Task::run);

            worker_ = std::jthread{ [this, simulation](std::stop_token token) {
                try
                {
                    trajectory_->replay_all(token);

                    if (not token.stop_requested())
                        simulation->run(analysis_plan_, token);
                }
                catch (const std::exception& exception)
                {
                    std::print("\nError: {}\n\n", exception.what());
                }
                visual_bridge_->publish_task(Task::pause);
            } };
            break;
        }

        case Task::replay: {
            visual_bridge_->publish_task(Task::replay);

            worker_ = std::jthread{ [this](std::stop_token token) {
                trajectory_->replay(token);
                visual_bridge_->publish_task(Task::pause);
            } };
            break;
        }

        case Task::pause: break;
    }

    return *this;
}

void Viewer::stop_worker()
{
    if (not worker_.joinable())
        return;

    worker_.request_stop();
    worker_.join();
}

void Viewer::consume_control_request()
{
    if (not visual_bridge_)
        return;

    if (const auto task{ visual_bridge_->consume_task_request() })
    {
        set_task(*task);
    }
}

Viewer& Viewer::align_camera_to(math::Vector<3> axis)
{
    if (not lattice_)
        return *this;

    auto up_axis{ axis.cross(math::Vector<3>::unit_z()) == math::Vector<3>{}
                     ? math::Vector<3>::unit_y()
                     : math::Vector<3>::unit_z() };
    auto top_surface{ lattice_->shape().vectors().dot(axis).normalized() *
                     lattice_->shape().vectors().dot(up_axis).norm() /
                     Magnum::Math::tan(camera_->field_of_view() / 2) };
    const auto center{ to_magnum(lattice_->shape().center()) };

    camera_->set_view_parameters(center + to_magnum(top_surface), center, to_magnum(up_axis));

    return *this;
}

void Viewer::drawEvent()
{
    if (visual_bridge_ and atoms_)
    {
        const auto changed{ visual_bridge_->consume(
            [this](lattice::Index index, SiteState state) { atoms_->update_point(index, state); }) };
        if (changed)
            atoms_->mark_dirty();
    }
    camera_->update();

    defaultFramebuffer.clear(FramebufferClear::Color | FramebufferClear::Depth).bind();
    Renderer::enable(Renderer::Feature::Blending);

    if (gui_->show_atoms() and atoms_)
        atoms_->draw(camera_->camera());
    if (gui_->show_frame() and frame_)
        frame_->draw(camera_->camera());
    if (gui_->show_axes() and axes_)
        axes_->draw(camera_->camera());

    Renderer::disable(Renderer::Feature::DepthTest);
    //Renderer::enable(Renderer::Feature::ScissorTest);

    gui_->draw();

    consume_control_request();

    //Renderer::disable(Renderer::Feature::ScissorTest);
    Renderer::enable(Renderer::Feature::DepthTest);

    swapBuffers();
    redraw();
}

void Viewer::viewportEvent(ViewportEvent& event)
{
    defaultFramebuffer.setViewport({ {}, event.framebufferSize() });
    index_buffer_.setViewport({ {}, event.framebufferSize() });
    color_buffer_.setStorage(RenderbufferFormat::RGBA8, event.framebufferSize());
    depth_buffer_.setStorage(RenderbufferFormat::DepthComponent, event.framebufferSize());

    gui_->relayout(
        Vector2{ event.windowSize() } / event.dpiScaling(),
        event.windowSize(),
        event.framebufferSize());

    camera_->reshape(event.windowSize(), event.framebufferSize());
}

using Pointer = Magnum::Platform::Sdl2Application::Pointer;

void Viewer::pointerPressEvent(PointerEvent& event)
{
    if (gui_->handlePointerPressEvent(event))
        return;

    if (event.pointer() != Pointer::MouseLeft)
        return;

    camera_->init_transformation(event.position());
}

void Viewer::pointerMoveEvent(PointerMoveEvent& event)
{
    if (gui_->handlePointerMoveEvent(event))
        return;

    if (not(event.pointers() & Pointer::MouseLeft))
        return;

    if (event.modifiers() & PointerMoveEvent::Modifier::Shift)
        camera_->translate(event.position());
    else
        camera_->rotate(event.position());
}

void Viewer::pointerReleaseEvent(PointerEvent& event)
{
    if (gui_->handlePointerReleaseEvent(event))
        return;

    if (event.pointer() == Pointer::MouseRight and atoms_)
    {
        atoms_->reset_highlights();
        gui_->clear_highlight();
    }
    else if (event.pointer() == Pointer::MouseLeft)
    {
        auto time{ std::chrono::steady_clock::now() };

        if (time - last_mouse_release_time_ <= std::chrono::milliseconds{ 500 } and
            (event.position() - last_mouse_click_position_).length() <= 10)
        {
            double_click_event(event);

            last_mouse_release_time_ = {};
            last_mouse_click_position_ = {};
        }
        else
        {
            last_mouse_release_time_ = time;
            last_mouse_click_position_ = event.position();
        }
    }
}

void Viewer::double_click_event(PointerEvent& event)
{
    if (not atoms_ or not visual_bridge_ or not lattice_)
        return;

    index_buffer_.clearColor(0, Magnum::Vector4ui{}).clear(FramebufferClear::Depth).bind();
    atoms_->draw(camera_->camera(), true);

    Vector2 const framebuffer_position =
        event.position() * Vector2{ framebufferSize() } / Vector2{ windowSize() };

    /* Rundung auf Pixelkoordinate */
    Vector2i rounded_position = Vector2i{ Magnum::Math::round(framebuffer_position) };

    /* Y-Achse flippen (Framebuffer origin unten) */
    rounded_position.y() = index_buffer_.viewport().sizeY() - rounded_position.y() - 1;

    auto color{ index_buffer_
            .read(
                Magnum::Range2Di::fromSize(rounded_position, { 1, 1 }),
                { Magnum::PixelFormat::RGBA8Unorm })
            .pixels<Magnum::Color4ub>()[0][0]
            .rgb() };
    auto index{ (color.r() << 16) + (color.g() << 8) + (color.b() << 0) - 1 };

    if (index >= 0 and index < lattice_->sites().size())
    {
        auto const site_index{ static_cast<lattice::Index>(index) };
        visual_bridge_->toggle_highlighted(site_index);
        gui_->highlight(site_index);
    }
}

void Viewer::keyPressEvent(KeyEvent& event)
{
    if (gui_->handleKeyPressEvent(event))
        return;

    switch (event.key())
    {
        break;
        case KeyEvent::Key::Home: camera_->reset(); break;
        case KeyEvent::Key::X: align_camera_to(math::Vector<3>::unit_x()); break;
        case KeyEvent::Key::Y: align_camera_to(math::Vector<3>::unit_y()); break;
        case KeyEvent::Key::Z: align_camera_to(math::Vector<3>::unit_z());
    }
}

void Viewer::keyReleaseEvent(KeyEvent& event)
{
    if (gui_->handleKeyReleaseEvent(event))
        return;
}

void Viewer::textInputEvent(TextInputEvent& event)
{
    if (gui_->handleTextInputEvent(event))
        return;
}

void Viewer::scrollEvent(ScrollEvent& event)
{
    if (gui_->handleScrollEvent(event))
        return;

    const auto delta = event.offset().y();
    if (abs(delta) < 1.0e-2f)
        return;

    camera_->zoom(1.0f - 0.1f * delta);
}

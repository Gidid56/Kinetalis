#include "pch.h"

#include "core.h"

#include "viewer.h"

#include "gui.h"
#include "scene/axes.h"
#include "scene/camera.h"
#include "scene/frame.h"

using namespace physics::unit::literals;

int viewer::Viewer::argc{ 0 };
char** viewer::Viewer::argv{ nullptr };

using namespace viewer;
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
      },
      index_buffer_{ defaultFramebuffer.viewport() }
{
    ImGui::CreateContext();
    ImGui::StyleColorsDark();
    ImPlot::CreateContext();
    ImPlot::StyleColorsDark();

    constexpr auto font_file{ "resources/fonts/Inter Regular.ttf" };
    ImGui::GetIO().Fonts->AddFontFromFileTTF(font_file, 18.0f);

    auto size{ defaultFramebuffer.viewport().size() };
    color_buffer_.setStorage(RenderbufferFormat::R32UI, size);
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

    // Limit the loop to 60 Hz.
    setSwapInterval(1);
    setMinimalLoopPeriod(16.67_msec);

    camera_ = std::make_unique<camera::ArcBall>(
        Vector3::zAxis(),
        Vector3{},
        Vector3::yAxis(),
        30.0_degf,
        1.E-1f,
        1.E+3f,
        windowSize(),
        framebufferSize());

    gui_ = std::make_unique<GUI>(*this, ImGui::GetCurrentContext());
}

Viewer::~Viewer()
{
    reset_scene();
    gui_.reset();

    ImPlot::DestroyContext();
    ImGui::DestroyContext();
}

Viewer& Viewer::load(std::unique_ptr<PhysicalView> physical)
{
    reset_scene();
    install({}, std::move(physical));
    return *this;
}

void Viewer::reset_scene()
{
    controller_.bind(nullptr);
    // The worker is joined before any observer, scene or state is destroyed.
    axes_.reset();
    frame_.reset();
    physical_.reset();
    session_.reset();
    last_mouse_release_time_ = {};
    last_mouse_click_position_ = {};
    gui_->reset();
}

void Viewer::install(std::unique_ptr<SessionInterface> session,
    std::unique_ptr<PhysicalView> physical)
{
    std::unique_ptr<scene::Frame> frame;
    if (physical)
        frame = std::make_unique<scene::Frame>(physical->geometry().shape());
    frame_ = std::move(frame);
    session_ = std::move(session);
    physical_ = std::move(physical);
    controller_.bind(session_.get(), physical_ ? physical_->replay() : nullptr);
    if (physical_)
        align_camera_to(math::Vector<3>::unit_z());
}

Viewer& Viewer::align_camera_to(math::Vector<3> axis)
{
    auto const* geometry_ = geometry();
    if (not geometry_)
        return *this;

    auto up_axis{ axis.cross(math::Vector<3>::unit_z()) == math::Vector<3>{}
                     ? math::Vector<3>::unit_y()
                     : math::Vector<3>::unit_z() };
    auto top_surface{ geometry_->shape().vectors().dot(axis).normalized() *
                     geometry_->shape().vectors().dot(up_axis).norm() /
                     Magnum::Math::tan(camera_->field_of_view() / 2) };
    const auto center{ to_magnum(geometry_->shape().center()) };

    constexpr float alignment_distance_scale{ 0.85f };
    camera_->set_view_parameters(center + alignment_distance_scale * to_magnum(top_surface), center, to_magnum(up_axis));

    return *this;
}

void Viewer::drawEvent()
{
    before_frame();
    if (physical_)
        physical_->synchronize(controller_.task());
    camera_->update();

    defaultFramebuffer.clear(FramebufferClear::Color | FramebufferClear::Depth).bind();
    Renderer::enable(Renderer::Feature::Blending);

    if (gui_->show_scene() and physical_)
        physical_->draw(camera_->camera());
    if (gui_->show_frame() and frame_)
        frame_->draw(camera_->camera());
    if (gui_->show_axes() and physical_)
    {
        if (not axes_)
            axes_ = std::make_unique<scene::Axes>(physical_->geometry().shape());
        axes_->draw(camera_->camera());
    }

    Renderer::disable(Renderer::Feature::DepthTest);
    Renderer::enable(Renderer::Feature::ScissorTest);

    gui_->draw();

    controller_.consume_request();

    Renderer::disable(Renderer::Feature::ScissorTest);
    Renderer::enable(Renderer::Feature::DepthTest);

    swapBuffers();
    redraw();
}

void Viewer::viewportEvent(ViewportEvent& event)
{
    defaultFramebuffer.setViewport({ {}, event.framebufferSize() });
    index_buffer_.setViewport({ {}, event.framebufferSize() });
    color_buffer_.setStorage(RenderbufferFormat::R32UI, event.framebufferSize());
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

    if (event.pointer() == Pointer::MouseRight and physical_)
    {
        physical_->synchronize(controller_.task());
        physical_->clear_selection();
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
    if (not physical_ or not gui_->show_scene())
        return;

    const auto size = index_buffer_.viewport().size();
    const auto window = windowSize();
    if (window.x() <= 0 or window.y() <= 0 or size.x() <= 0 or size.y() <= 0)
        return;
    const Vector2 position = event.position() * Vector2{ size } / Vector2{ window };
    if (position.x() < 0 or position.y() < 0 or position.x() >= size.x() or position.y() >= size.y())
        return;
    auto pixel = Vector2i{ position };
    pixel.y() = size.y() - pixel.y() - 1;

    physical_->synchronize(controller_.task());
    Renderer::disable(Renderer::Feature::Blending);
    Renderer::disable(Renderer::Feature::ScissorTest);
    Renderer::enable(Renderer::Feature::DepthTest);
    Renderer::setDepthMask(true);
    index_buffer_.bind();
    index_buffer_.clearColor(0, Magnum::Vector4ui{}).clear(FramebufferClear::Depth);
    physical_->draw(camera_->camera(), true);
    const auto image = index_buffer_.read(Magnum::Range2Di::fromSize(pixel, { 1, 1 }),
        { Magnum::PixelFormat::R32UI });
    const auto id = image.pixels<Magnum::UnsignedInt>()[0][0];
    defaultFramebuffer.bind();
    Renderer::enable(Renderer::Feature::Blending);
    if (id)
        physical_->select(id);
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

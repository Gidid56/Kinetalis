#include "lines.h"
#include <cmath>
#include <algorithm>
#include <limits>
#include <stdexcept>

using namespace viewer;
using namespace viewer::rendering;
using namespace Magnum::GL;

Lines::Lines() : mesh_{MeshPrimitive::Lines}
{
    mesh_.addVertexBuffer(buffer_, 0, GenericGL3D::Position{}, GenericGL3D::Color4{});
}

void Lines::set(std::span<Line const> lines, std::span<Arrow const> arrows)
{
    vertices_.clear();
    auto line = [&](Vector3 from, Vector3 to, Color4 color) {
        vertices_.push_back({from, color});
        vertices_.push_back({to, color});
    };
    for (auto const& item : lines) line(item.from, item.to, item.color);
    for (auto const& arrow : arrows)
    {
        auto const length = arrow.vector.length();
        if (not std::isfinite(length) or length <= 0.f) continue;
        auto const tip = arrow.origin + arrow.vector;
        auto const direction = arrow.vector / length;
        auto const reference = std::abs(direction.z()) < .9f ? Vector3::zAxis() : Vector3::yAxis();
        auto const side = Magnum::Math::cross(direction, reference).normalized() * (.12f * length);
        auto const base = tip - .25f * arrow.vector;
        line(arrow.origin, tip, arrow.color);
        line(tip, base + side, arrow.color);
        line(tip, base - side, arrow.color);
    }
    if (vertices_.size() > static_cast<std::size_t>(std::numeric_limits<Magnum::Int>::max()))
        throw std::length_error{"Too many line vertices."};
    dirty_ = true;
}

void Lines::draw(Camera3D& camera)
{
    if (dirty_)
    {
        buffer_.setData(vertices_, BufferUsage::StreamDraw);
        mesh_.setCount(static_cast<Magnum::Int>(vertices_.size()));
        dirty_ = false;
    }
    shader_.setTransformationProjectionMatrix(camera.projectionMatrix() * camera.cameraMatrix())
        .draw(mesh_);
}

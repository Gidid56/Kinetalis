#include "axes.h"
#include "lattice/shapes.h"
#include <algorithm>
#include <array>
#include <cmath>

using namespace viewer;
using namespace viewer::scene;

float Axes::length(lattice::Shape const& shape)
{
    const auto extent = to_magnum(shape.outer_cuboid());
    const auto longest = std::max({extent.x(), extent.y(), extent.z()});
    return std::isfinite(longest) and longest > 0.f ? .25f * longest : 0.f;
}

Axes::Axes(lattice::Shape const& shape)
    : style_{.length = length(shape), .color = rendering::OrientationColor::axes},
      arrows_{std::array{
          Vector3::xAxis(style_.length * .5f),
          Vector3::yAxis(style_.length * .5f),
          Vector3::zAxis(style_.length * .5f)}}
{
    arrows_.set(0, rendering::pack_orientation(math::Vector<3>::unit_x()));
    arrows_.set(1, rendering::pack_orientation(math::Vector<3>::unit_y()));
    arrows_.set(2, rendering::pack_orientation(math::Vector<3>::unit_z()));
}

void Axes::draw(Camera3D& camera)
{
    if (style_.length > 0.f) arrows_.draw(camera, style_);
}

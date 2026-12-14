#include "spheres.h"
#include <stdexcept>
#include <limits>

using namespace viewer;
using namespace viewer::rendering;
using namespace Magnum::GL;

namespace
{
    std::size_t checked_count(std::size_t count)
    {
        if (count > static_cast<std::size_t>(std::numeric_limits<Magnum::Int>::max()))
            throw std::length_error{"Too many spheres for one GPU mesh."};
        return count;
    }
}

Spheres::Spheres(std::size_t count)
    : spheres_(checked_count(count)), count_{ count }, mesh_{ MeshPrimitive::Points }
{

    mesh_.addVertexBuffer(buffer_, 0, GenericGL3D::Position{},
        Attribute<1, Magnum::Float>{}, GenericGL3D::Color4{},
        Attribute<3, Magnum::UnsignedInt>{});
    shader_.set_ambient_color(Color3{ 0.15f })
        .set_specular_color(Color3{ 0.15f }).set_light_intensity(0.75f)
        .set_shininess(10.0f);
}

void Spheres::set(std::size_t index, Sphere const& sphere)
{
    auto& current = spheres_.at(index);
    // Hidden slots carry no visible attributes and need no GPU update.
    if (current.radius == 0.f and sphere.radius == 0.f)
        return;
    current = sphere;
    first_dirty_ = std::min(first_dirty_, index);
    end_dirty_ = std::max(end_dirty_, index + 1);
}

void Spheres::set_overlays(std::span<Sphere const> spheres)
{
    if (spheres.size() > static_cast<std::size_t>(std::numeric_limits<Magnum::Int>::max()) - count_)
        throw std::length_error{"Too many overlay spheres."};
    if (spheres_.size() == count_ + spheres.size())
    {
        // With unchanged storage size, update only the overlay tail.
        for (std::size_t i{}; i < spheres.size(); ++i)
            set(count_ + i, spheres[i]);
        return;
    }
    spheres_.resize(count_ + spheres.size());
    std::copy(spheres.begin(), spheres.end(), spheres_.begin() + count_);
    reallocate_ = true;
}

void Spheres::upload()
{
    if (reallocate_)
    {
        buffer_.setData(spheres_, BufferUsage::StreamDraw);
        mesh_.setCount(static_cast<Magnum::Int>(spheres_.size()));
        reallocate_ = false;
    }
    else if (end_dirty_ > first_dirty_)
    {
        // A single contiguous dirty range avoids uploading the whole buffer
        // for local changes; dispersed updates may span most of the mesh.
        buffer_.setSubData(static_cast<std::ptrdiff_t>(first_dirty_ * sizeof(Sphere)),
            Corrade::Containers::ArrayView<const Sphere>{
                spheres_.data() + first_dirty_, end_dirty_ - first_dirty_});
    }
    first_dirty_ = std::numeric_limits<std::size_t>::max();
    end_dirty_ = 0;
}

void Spheres::draw(Camera3D& camera, bool picking, float radius_scale, Slice const& slice)
{
    upload();
    auto& shader = picking ? picking_shader_ : shader_;
    shader.set_transformation_matrix(camera.cameraMatrix())
        .set_projection_matrix(camera.projectionMatrix())
        .set_scale(camera.viewport().y() * camera.projectionMatrix()[1][1])
        .set_radius_scale(radius_scale)
        .set_slice(slice)
        .draw(mesh_);
}

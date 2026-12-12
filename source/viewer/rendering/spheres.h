#pragma once
#include "viewer/core.h"
#include "sphere_shaders.h"
#include <vector>
#include <span>
#include <limits>
#include <algorithm>

namespace viewer::rendering
{
    // Packed vertex layout in rendering units (nm), not physical atom data.
    struct Sphere
    {
        Vector3 position{};
        float radius{};
        Color4 color{};
        ObjectId id{};
    };

    class Spheres
    {
    public:
        explicit Spheres(std::size_t count);
        void set(std::size_t index, Sphere const& sphere);
        void set_overlays(std::span<Sphere const> spheres);
        void draw(Camera3D&, bool picking = false, float radius_scale = 1.f, Slice const& = {});

    private:
        void upload();
        std::vector<Sphere> spheres_;
        std::size_t count_{};
        std::size_t first_dirty_{std::numeric_limits<std::size_t>::max()}, end_dirty_{};
        bool reallocate_{true};
        SphereShaders shader_{false}, picking_shader_{true};
        Mesh mesh_;
        Buffer buffer_;
    };
}

#pragma once
#include "viewer/core.h"
#include "orientation.h"
#include <cstddef>
#include <limits>
#include <memory>
#include <span>
#include <vector>

namespace viewer::rendering
{
    enum class OrientationColor { projection, azimuth, cartesian, axes };

    struct ArrowStyle
    {
        bool spheres{};
        float length{.3f};
        static constexpr float width{.18f}; // head radius relative to length
        OrientationColor color{OrientationColor::projection};
        int projection_axis{2};
        bool slice{};
        int slice_axis{2};
        float slice_min{}, slice_max{};
        ObjectId selected{};
    };

    // Instanced low-poly arrows and optional sphere impostors share two
    // buffers: immutable positions and one packed orientation per site.
    class Arrows
    {
    public:
        explicit Arrows(std::span<Vector3 const> positions);
        ~Arrows();
        void set(std::size_t index, Orientation);
        void draw(Camera3D&, ArrowStyle const&, bool picking = false);

    private:
        class Shader;
        void upload();
        std::vector<Orientation> orientations_;
        std::size_t first_dirty_{std::numeric_limits<std::size_t>::max()}, end_dirty_{};
        Buffer vertices_, positions_, directions_;
        Mesh arrows_, spheres_;
        std::unique_ptr<Shader> arrow_shader_, arrow_picking_, sphere_shader_, sphere_picking_;
    };
}

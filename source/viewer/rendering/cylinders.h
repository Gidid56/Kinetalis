#pragma once
#include "viewer/core.h"
#include <memory>
#include <span>

namespace viewer::rendering
{
    struct Cylinder
    {
        Vector3 from{}, to{};
        float radius{};
        Color4 color{};
        ObjectId id{};
    };

    // A reusable solid cylinder mesh instanced between arbitrary endpoints.
    class Cylinders
    {
    public:
        Cylinders();
        ~Cylinders();
        void set(std::span<Cylinder const>);
        void draw(Camera3D&, bool picking = false);

    private:
        class Shader;
        Buffer vertices_, instances_;
        Mesh mesh_;
        std::unique_ptr<Shader> shader_, picking_shader_;
        std::size_t count_{};
    };
}

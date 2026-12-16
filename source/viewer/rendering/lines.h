#pragma once
#include "viewer/core.h"
#include <span>
#include <vector>

namespace viewer::rendering
{
    struct Line
    {
        Vector3 from{}, to{};
        Color4 color{};
    };

    struct Arrow
    {
        Vector3 origin{}, vector{};
        Color4 color{};
    };

    // Generic colored line and arrow overlays. The current backend renders
    // these as wire primitives; selectable solid arrows can be added by a
    // spin visualization without changing the viewer/session contract.
    class Lines
    {
    public:
        Lines();
        void set(std::span<Line const>, std::span<Arrow const> arrows = {});
        void draw(Camera3D&);

    private:
        struct Vertex { Vector3 position; Color4 color; };
        std::vector<Vertex> vertices_;
        Mesh mesh_;
        Buffer buffer_;
        FlatGL3D shader_{FlatGL3D::Configuration{}.setFlags(FlatGL3D::Flag::VertexColor)};
        bool dirty_{true};
    };
}

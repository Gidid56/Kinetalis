#pragma once
#include "viewer/rendering/arrows.h"

class viewer::scene::Axes
{
public:
    explicit Axes(lattice::Shape const&);

    void draw(Camera3D&);

private:
    static float length(lattice::Shape const&);
    rendering::ArrowStyle style_;
    rendering::Arrows arrows_;
};

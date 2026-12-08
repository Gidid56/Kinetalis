#pragma once
#include "viewer/core.h"

class viewer::scene::Frame
{
public:
    explicit Frame(lattice::Shape const&);

    void draw(Camera3D&);

private:
    Mesh inner_mesh_, outer_mesh_;
    Matrix4 inner_transform_, outer_transform_;
    FlatGL3D shader_{};
};

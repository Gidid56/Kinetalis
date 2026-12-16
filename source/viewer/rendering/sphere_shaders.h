#pragma once
#include "viewer/core.h"
#include "slice.h"

class viewer::rendering::SphereShaders : public Magnum::GL::AbstractShaderProgram
{
public:
    explicit SphereShaders(bool picking);

    SphereShaders& set_transformation_matrix(Magnum::Matrix4 const&);
    SphereShaders& set_projection_matrix(Magnum::Matrix4 const&);
    SphereShaders& set_ambient_color(Magnum::Color3 const&);
    SphereShaders& set_specular_color(Magnum::Color3 const&);
    SphereShaders& set_light_intensity(Magnum::Float);
    SphereShaders& set_shininess(Magnum::Float);
    SphereShaders& set_scale(Magnum::Float);
    SphereShaders& set_radius_scale(float);
    SphereShaders& set_slice(viewer::rendering::Slice const&);


private:
    Magnum::Int transformation_matrix_, projection_matrix_, ambient_color_, specular_color_,
        light_intensity_{-1}, shininess_{-1}, scale_, radius_scale_, slice_axis_, slice_range_;

};

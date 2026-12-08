#pragma once
#include "viewer/core.h"

class viewer::atoms::Shaders : public Magnum::GL::AbstractShaderProgram
{
public:
    explicit Shaders();

    Shaders& set_transformation_matrix(Magnum::Matrix4 const&);
    Shaders& set_projection_matrix(Magnum::Matrix4 const&);
    Shaders& set_ambient_color(Magnum::Color3 const&);
    Shaders& set_specular_color(Magnum::Color3 const&);
    Shaders& set_light_intensity(Magnum::Float);
    Shaders& set_shininess(Magnum::Float);
    Shaders& set_scale(Magnum::Float);

    Shaders& set_show_id(bool);

private:
    Magnum::Int transformation_matrix_, projection_matrix_, ambient_color_, specular_color_,
        light_intensity_, shininess_, scale_,

        show_id_;
};

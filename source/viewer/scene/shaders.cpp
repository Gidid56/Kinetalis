#include "pch.h"

#include "viewer/core.h"

#include "shaders.h"

using namespace viewer;
using namespace Magnum::GL;
using atoms::Shaders;

// TODO Compile the resources with CMake (resources.conf)

Shaders::Shaders()
{
    Shader vert{ Version::GL460, Shader::Type::Vertex };
    Shader frag{ Version::GL460, Shader::Type::Fragment };

    vert.addFile("resources/shaders/shader.vert");
    frag.addFile("resources/shaders/shader.frag");

    if (not vert.compile() or not frag.compile())
        throw std::runtime_error{ "Failed to compile atom shaders." };

    attachShaders({ vert, frag });

    if (not link())
        throw std::runtime_error{ "Failed to link atom shader program." };

    transformation_matrix_ = uniformLocation("transformationMatrix_");
    projection_matrix_ = uniformLocation("projectionMatrix_");
    ambient_color_ = uniformLocation("ambientColor_");
    specular_color_ = uniformLocation("specularColor_");
    light_intensity_ = uniformLocation("lightIntensity_");
    shininess_ = uniformLocation("shininess_");
    scale_ = uniformLocation("scale_");

    show_id_ = uniformLocation("showID_");
}

Shaders& Shaders::set_transformation_matrix(Magnum::Matrix4 const& matrix)
{
    setUniform(transformation_matrix_, matrix);
    return *this;
}

Shaders& Shaders::set_projection_matrix(Magnum::Matrix4 const& matrix)
{
    setUniform(projection_matrix_, matrix);
    return *this;
}

Shaders& Shaders::set_ambient_color(Magnum::Color3 const& ambient_color)
{
    setUniform(ambient_color_, ambient_color);
    return *this;
}

Shaders& Shaders::set_specular_color(Magnum::Color3 const& specular_color)
{
    setUniform(specular_color_, specular_color);
    return *this;
}

Shaders& Shaders::set_light_intensity(Magnum::Float light_intensity)
{
    setUniform(light_intensity_, light_intensity);
    return *this;
}

Shaders& Shaders::set_shininess(Magnum::Float shininess)
{
    setUniform(shininess_, shininess);
    return *this;
}

Shaders& Shaders::set_scale(Magnum::Float scale)
{
    setUniform(scale_, scale);
    return *this;
}

Shaders& Shaders::set_show_id(bool show_id)
{
    setUniform(show_id_, show_id);
    return *this;
}

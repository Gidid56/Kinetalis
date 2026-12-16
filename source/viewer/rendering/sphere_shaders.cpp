#include "pch.h"

#include "viewer/core.h"

#include "sphere_shaders.h"

using namespace viewer;
using namespace Magnum::GL;
using rendering::SphereShaders;

// TODO Compile the resources with CMake (resources.conf)

SphereShaders::SphereShaders(bool picking)
{
    Shader vert{ Version::GL460, Shader::Type::Vertex };
    Shader frag{ Version::GL460, Shader::Type::Fragment };

    if (picking)
    {
        vert.addSource("#define PICKING\n");
        frag.addSource("#define PICKING\n");
    }

    vert.addFile("resources/shaders/shader.vert");
    frag.addFile("resources/shaders/shader.frag");

    if (not vert.compile() or not frag.compile())
        throw std::runtime_error{ "Failed to compile sphere shaders." };

    attachShaders({ vert, frag });

    if (not link())
        throw std::runtime_error{ "Failed to link sphere shader program." };

    transformation_matrix_ = uniformLocation("transformationMatrix_");
    projection_matrix_ = uniformLocation("projectionMatrix_");
    if (not picking)
    {
        ambient_color_ = uniformLocation("ambientColor_");
        specular_color_ = uniformLocation("specularColor_");
        light_intensity_ = uniformLocation("lightIntensity_");
        shininess_ = uniformLocation("shininess_");
    }
    scale_ = uniformLocation("scale_");
    radius_scale_ = uniformLocation("radiusScale_");
    slice_axis_ = uniformLocation("sliceAxis_");
    slice_range_ = uniformLocation("sliceRange_");

}

SphereShaders& SphereShaders::set_transformation_matrix(Magnum::Matrix4 const& matrix)
{
    setUniform(transformation_matrix_, matrix);
    return *this;
}

SphereShaders& SphereShaders::set_projection_matrix(Magnum::Matrix4 const& matrix)
{
    setUniform(projection_matrix_, matrix);
    return *this;
}

SphereShaders& SphereShaders::set_ambient_color(Magnum::Color3 const& ambient_color)
{
    setUniform(ambient_color_, ambient_color);
    return *this;
}

SphereShaders& SphereShaders::set_specular_color(Magnum::Color3 const& specular_color)
{
    setUniform(specular_color_, specular_color);
    return *this;
}

SphereShaders& SphereShaders::set_light_intensity(Magnum::Float light_intensity)
{
    setUniform(light_intensity_, light_intensity);
    return *this;
}

SphereShaders& SphereShaders::set_shininess(Magnum::Float shininess)
{
    setUniform(shininess_, shininess);
    return *this;
}

SphereShaders& SphereShaders::set_scale(Magnum::Float scale)
{
    setUniform(scale_, scale);
    return *this;
}

SphereShaders& SphereShaders::set_radius_scale(float scale)
{
    setUniform(radius_scale_, scale);
    return *this;
}

SphereShaders& SphereShaders::set_slice(viewer::rendering::Slice const& slice)
{
    setUniform(slice_axis_, slice.axis);
    setUniform(slice_range_, Vector2{slice.minimum, slice.maximum});
    return *this;
}

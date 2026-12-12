#include "arrows.h"
#include <Magnum/GL/AbstractShaderProgram.h>
#include <algorithm>
#include <cmath>
#include <numbers>
#include <stdexcept>

using namespace viewer;
using namespace viewer::rendering;
using namespace Magnum::GL;

namespace
{
    struct Vertex { Vector3 position, normal; };

    std::vector<Vertex> arrow_mesh()
    {
        std::vector<Vertex> vertices;
        auto triangle = [&](Vector3 a, Vector3 b, Vector3 c) {
            const auto normal = Magnum::Math::cross(b - a, c - a).normalized();
            vertices.push_back({a, normal});
            vertices.push_back({b, normal});
            vertices.push_back({c, normal});
        };
        constexpr int segments{8};
        auto ring = [](int i, float radius, float z) {
            const float angle = 2.f * std::numbers::pi_v<float> * i / segments;
            return Vector3{radius * std::cos(angle), radius * std::sin(angle), z};
        };
        for (int i{}; i < segments; ++i)
        {
            const auto a = ring(i, .4f, -.5f), b = ring(i+1, .4f, -.5f);
            const auto c = ring(i, .4f, .15f), d = ring(i+1, .4f, .15f);
            const auto e = ring(i, 1.f, .15f), f = ring(i+1, 1.f, .15f);
            triangle(a, b, d); triangle(a, d, c); // shaft
            triangle({0.f, 0.f, -.5f}, b, a);     // bottom
            triangle(c, f, e); triangle(c, d, f); // underside of head
            triangle(e, f, {0.f, 0.f, .5f});      // cone
        }
        return vertices;
    }

    // Embedded GLSL keeps this self-contained and avoids an additional
    // runtime shader resource/copy dependency for clients of the renderer.
    constexpr char vertex_source[] = R"glsl(
#ifdef SPHERES
layout(location=2) in vec3 center;
layout(location=3) in uint packedDirection;
#else
layout(location=0) in vec3 vertex;
layout(location=1) in vec3 normal;
layout(location=2) in vec3 center;
layout(location=3) in uint packedDirection;
#endif
uniform mat4 cameraMatrix;
uniform mat4 projectionMatrix;
uniform float glyphLength;
uniform float glyphWidth;
uniform int sliceAxis;
uniform vec2 sliceRange;
#ifndef PICKING
uniform int colorMode;
uniform int projectionAxis;
uniform uint selectedId;
flat out vec3 color;
#endif
#ifdef SPHERES
uniform float pointScale;
flat out vec3 viewCenter;
flat out float radius;
#else
#ifndef PICKING
out vec3 viewNormal;
#endif
#endif
flat out uint objectId;

float component(uint word, uint shift)
{
    int q = int((word >> shift) & 1023u);
    return float(q >= 512 ? q - 1024 : q) / 511.0;
}
vec3 direction()
{
    vec3 v = vec3(component(packedDirection, 0u),
                  component(packedDirection, 10u),
                  component(packedDirection, 20u));
    return dot(v,v) > 0.0 ? normalize(v) : vec3(0,0,1);
}
#ifndef PICKING
vec3 spinColor(vec3 s)
{
    if (colorMode == 3) return abs(s);
    if (colorMode == 2) return 0.5 + 0.5*s;
    if (colorMode == 1) {
        if (dot(s.xy,s.xy) < 1e-8) return vec3(0.75);
        float hue = atan(s.y,s.x) / 6.28318530718;
        vec3 rgb = clamp(abs(fract(hue + vec3(0,2.0/3.0,1.0/3.0))*6.0-3.0)-1.0,0.0,1.0);
        return mix(vec3(1),rgb,0.8);
    }
    float p = s[projectionAxis];
    return mix(vec3(0.88), p < 0.0 ? vec3(0.13,0.4,0.75) : vec3(0.72,0.09,0.16), abs(p));
}
#endif
void main()
{
#ifdef SPHERES
    objectId = uint(gl_VertexID)+1u;
#else
    objectId = uint(gl_InstanceID)+1u;
#endif
    if (sliceAxis >= 0 && (center[sliceAxis] < sliceRange.x || center[sliceAxis] > sliceRange.y)) {
        gl_Position = vec4(2,2,2,1);
#ifdef SPHERES
        gl_PointSize = 1.0;
#endif
        return;
    }
    vec3 s = direction();
#ifndef PICKING
    color = spinColor(s);
    if (objectId == selectedId) color = mix(color, vec3(1,1,0.15), 0.75);
#endif
#ifdef SPHERES
    radius = glyphLength * 0.5;
    viewCenter = (cameraMatrix*vec4(center,1)).xyz;
    gl_Position = projectionMatrix*vec4(viewCenter,1);
    gl_PointSize = pointScale*radius/gl_Position.w;
#else
    vec3 ref = abs(s.z) < 0.9 ? vec3(0,0,1) : vec3(0,1,0);
    vec3 x = normalize(cross(ref,s));
    mat3 basis = mat3(x,cross(s,x),s);
    vec3 scale = vec3(glyphWidth*glyphLength,glyphWidth*glyphLength,glyphLength);
    vec3 world = center + basis*(vertex*scale);
    gl_Position = projectionMatrix*cameraMatrix*vec4(world,1);
#ifndef PICKING
    viewNormal = mat3(cameraMatrix)*basis*(normal/scale);
#endif
#endif
}
)glsl";

    constexpr char fragment_source[] = R"glsl(
flat in uint objectId;
#ifdef SPHERES
uniform mat4 projectionMatrix;
flat in vec3 viewCenter;
flat in float radius;
#else
#ifndef PICKING
in vec3 viewNormal;
#endif
#endif
#ifdef PICKING
layout(location=0) out uint fragmentId;
#else
flat in vec3 color;
layout(location=0) out vec4 fragmentColor;
#endif
void main()
{
#ifdef SPHERES
    vec2 xy = gl_PointCoord*vec2(2,-2)+vec2(-1,1);
    float rr = dot(xy,xy);
    if (rr > 1.0) discard;
    vec3 n = vec3(xy,sqrt(1.0-rr));
    vec4 clip = projectionMatrix*vec4(viewCenter+radius*n,1);
    gl_FragDepth = (gl_DepthRange.diff*clip.z/clip.w + gl_DepthRange.near + gl_DepthRange.far)*0.5;
#endif
#ifdef PICKING
    fragmentId = objectId;
#else
#ifndef SPHERES
    vec3 n = normalize(viewNormal);
#endif
    float diffuse = max(dot(n,normalize(vec3(0.3,0.4,1.0))),0.0);
    fragmentColor = vec4(color*(0.35+0.65*diffuse),1.0);
#endif
}
)glsl";
}

class Arrows::Shader : public AbstractShaderProgram
{
public:
    Shader(bool spheres, bool picking) : spheres_{spheres}, picking_{picking}
    {
        Magnum::GL::Shader vert{Version::GL460, Magnum::GL::Shader::Type::Vertex};
        Magnum::GL::Shader frag{Version::GL460, Magnum::GL::Shader::Type::Fragment};
        for (auto* shader : {&vert, &frag})
        {
            if (spheres) shader->addSource("#define SPHERES\n");
            if (picking) shader->addSource("#define PICKING\n");
        }
        vert.addSource(vertex_source);
        frag.addSource(fragment_source);
        if (not vert.compile() or not frag.compile())
            throw std::runtime_error{"Failed to compile orientation shaders."};
        attachShaders({vert, frag});
        if (not link()) throw std::runtime_error{"Failed to link orientation shaders."};
        camera_ = uniformLocation("cameraMatrix");
        projection_ = uniformLocation("projectionMatrix");
        length_ = uniformLocation("glyphLength");
        slice_axis_ = uniformLocation("sliceAxis");
        slice_range_ = uniformLocation("sliceRange");
        if (spheres_) point_scale_ = uniformLocation("pointScale");
        else width_ = uniformLocation("glyphWidth");
        if (not picking_)
        {
            color_ = uniformLocation("colorMode");
            projection_axis_ = uniformLocation("projectionAxis");
            selected_ = uniformLocation("selectedId");
        }
    }

    void render(Mesh& mesh, Camera3D& camera, ArrowStyle const& style)
    {
        setUniform(camera_, camera.cameraMatrix());
        setUniform(projection_, camera.projectionMatrix());
        setUniform(length_, std::max(style.length, 1.e-6f));
        setUniform(slice_axis_, style.slice ? style.slice_axis : -1);
        setUniform(slice_range_, Vector2{style.slice_min, style.slice_max});
        if (spheres_) setUniform(point_scale_, camera.viewport().y()*camera.projectionMatrix()[1][1]);
        else setUniform(width_, ArrowStyle::width);
        if (not picking_)
        {
            setUniform(color_, static_cast<int>(style.color));
            setUniform(projection_axis_, style.projection_axis);
            setUniform(selected_, style.selected);
        }
        draw(mesh);
    }

private:
    bool spheres_, picking_;
    Magnum::Int camera_{}, projection_{}, length_{}, width_{}, point_scale_{},
        slice_axis_{}, slice_range_{}, color_{}, projection_axis_{}, selected_{};
};

Arrows::Arrows(std::span<Vector3 const> positions)
    : arrows_{MeshPrimitive::Triangles}, spheres_{MeshPrimitive::Points}
{
    if (positions.size() > static_cast<std::size_t>(std::numeric_limits<Magnum::Int>::max()))
        throw std::length_error{"Too many orientation glyphs for one GPU mesh."};
    orientations_.resize(positions.size());
    const auto vertices = arrow_mesh();
    vertices_.setData(vertices, BufferUsage::StaticDraw);
    positions_.setData(Corrade::Containers::ArrayView<const Vector3>{positions.data(), positions.size()},
        BufferUsage::StaticDraw);
    directions_.setData(orientations_, BufferUsage::StreamDraw);

    arrows_.addVertexBuffer(vertices_, 0, Attribute<0, Vector3>{}, Attribute<1, Vector3>{})
        .addVertexBufferInstanced(positions_, 1, 0, Attribute<2, Vector3>{})
        .addVertexBufferInstanced(directions_, 1, 0, Attribute<3, Magnum::UnsignedInt>{})
        .setCount(static_cast<Magnum::Int>(vertices.size()))
        .setInstanceCount(static_cast<Magnum::Int>(positions.size()));
    spheres_.addVertexBuffer(positions_, 0, Attribute<2, Vector3>{})
        .addVertexBuffer(directions_, 0, Attribute<3, Magnum::UnsignedInt>{})
        .setCount(static_cast<Magnum::Int>(positions.size()));

    arrow_shader_ = std::make_unique<Shader>(false,false);
    arrow_picking_ = std::make_unique<Shader>(false,true);
    sphere_shader_ = std::make_unique<Shader>(true,false);
    sphere_picking_ = std::make_unique<Shader>(true,true);
}

Arrows::~Arrows() = default;

void Arrows::set(std::size_t index, Orientation value)
{
    if (orientations_.at(index) == value) return;
    orientations_[index] = value;
    first_dirty_ = std::min(first_dirty_, index);
    end_dirty_ = std::max(end_dirty_, index+1);
}

void Arrows::upload()
{
    if (end_dirty_ > first_dirty_)
        directions_.setSubData(static_cast<std::ptrdiff_t>(first_dirty_*sizeof(Orientation)),
            Corrade::Containers::ArrayView<const Orientation>{
                orientations_.data()+first_dirty_, end_dirty_-first_dirty_});
    first_dirty_ = std::numeric_limits<std::size_t>::max();
    end_dirty_ = 0;
}

void Arrows::draw(Camera3D& camera, ArrowStyle const& style, bool picking)
{
    if (orientations_.empty()) return;
    upload();
    if (style.spheres)
        (picking ? *sphere_picking_ : *sphere_shader_).render(spheres_, camera, style);
    else
        (picking ? *arrow_picking_ : *arrow_shader_).render(arrows_, camera, style);
}

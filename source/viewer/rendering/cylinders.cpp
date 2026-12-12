#include "cylinders.h"
#include <Magnum/GL/AbstractShaderProgram.h>
#include <cmath>
#include <limits>
#include <numbers>
#include <stdexcept>
#include <vector>

using namespace viewer;
using namespace viewer::rendering;
using namespace Magnum::GL;

namespace
{
    struct Vertex { Vector3 position, normal; };

    std::vector<Vertex> cylinder_mesh()
    {
        constexpr int segments{12};
        std::vector<Vertex> vertices;
        for (int i{}; i < segments; ++i)
        {
            auto radial = [](int index) {
                const auto angle{2.f * std::numbers::pi_v<float> * index / segments};
                return Vector3{std::cos(angle), std::sin(angle), 0.f};
            };
            const auto a{radial(i)}, b{radial(i+1)};
            const auto c{a + Vector3::zAxis()}, d{b + Vector3::zAxis()};
            vertices.insert(vertices.end(), {{a,a}, {b,b}, {d,b}, {a,a}, {d,b}, {c,a}});
            const auto bottom{-Vector3::zAxis()}, top{Vector3::zAxis()};
            vertices.insert(vertices.end(), {{{},bottom}, {b,bottom}, {a,bottom},
                {top,top}, {c,top}, {d,top}});
        }
        return vertices;
    }

    constexpr char vertex_source[] = R"glsl(
layout(location=0) in vec3 vertex;
layout(location=1) in vec3 normal;
layout(location=2) in vec3 from;
layout(location=3) in vec3 to;
layout(location=4) in float radius;
layout(location=5) in vec4 instanceColor;
layout(location=6) in uint instanceId;
uniform mat4 cameraMatrix;
uniform mat4 projectionMatrix;
#ifdef PICKING
flat out uint objectId;
#else
out vec3 viewNormal;
flat out vec4 color;
#endif
void main()
{
    vec3 delta = to - from;
    float len = length(delta);
    if (len <= 0.0 || radius <= 0.0) {
        gl_Position = vec4(2,2,2,1);
        return;
    }
    vec3 z = delta / len;
    vec3 ref = abs(z.z) < 0.9 ? vec3(0,0,1) : vec3(0,1,0);
    vec3 x = normalize(cross(ref,z));
    mat3 basis = mat3(x,cross(z,x),z);
    vec3 world = from + basis * (vertex * vec3(radius,radius,len));
    gl_Position = projectionMatrix * cameraMatrix * vec4(world,1);
#ifdef PICKING
    objectId = instanceId;
#else
    viewNormal = mat3(cameraMatrix) * basis * normal;
    color = instanceColor;
#endif
}
)glsl";

    constexpr char fragment_source[] = R"glsl(
#ifdef PICKING
flat in uint objectId;
layout(location=0) out uint fragmentId;
#else
in vec3 viewNormal;
flat in vec4 color;
layout(location=0) out vec4 fragmentColor;
#endif
void main()
{
#ifdef PICKING
    if (objectId == 0u) discard;
    fragmentId = objectId;
#else
    float diffuse = max(dot(normalize(viewNormal),normalize(vec3(0.3,0.4,1))),0.0);
    fragmentColor = vec4(color.rgb*(0.35+0.65*diffuse),color.a);
#endif
}
)glsl";
}

class Cylinders::Shader : public AbstractShaderProgram
{
public:
    explicit Shader(bool picking)
    {
        Magnum::GL::Shader vert{Version::GL460, Magnum::GL::Shader::Type::Vertex};
        Magnum::GL::Shader frag{Version::GL460, Magnum::GL::Shader::Type::Fragment};
        if (picking)
        {
            vert.addSource("#define PICKING\n");
            frag.addSource("#define PICKING\n");
        }
        vert.addSource(vertex_source);
        frag.addSource(fragment_source);
        if (not vert.compile() or not frag.compile())
            throw std::runtime_error{"Failed to compile cylinder shaders."};
        attachShaders({vert, frag});
        if (not link()) throw std::runtime_error{"Failed to link cylinder shaders."};
        camera_ = uniformLocation("cameraMatrix");
        projection_ = uniformLocation("projectionMatrix");
    }

    void render(Mesh& mesh, Camera3D& camera)
    {
        setUniform(camera_, camera.cameraMatrix());
        setUniform(projection_, camera.projectionMatrix());
        draw(mesh);
    }
private:
    Magnum::Int camera_{}, projection_{};
};

Cylinders::Cylinders() : mesh_{MeshPrimitive::Triangles}
{
    const auto vertices{cylinder_mesh()};
    vertices_.setData(vertices, BufferUsage::StaticDraw);
    mesh_.addVertexBuffer(vertices_, 0, Attribute<0, Vector3>{}, Attribute<1, Vector3>{})
        .addVertexBufferInstanced(instances_, 1, 0, Attribute<2, Vector3>{}, Attribute<3, Vector3>{},
            Attribute<4, Magnum::Float>{}, Attribute<5, Color4>{}, Attribute<6, Magnum::UnsignedInt>{})
        .setCount(static_cast<Magnum::Int>(vertices.size()))
        .setInstanceCount(0);
    shader_ = std::make_unique<Shader>(false);
    picking_shader_ = std::make_unique<Shader>(true);
}

Cylinders::~Cylinders() = default;

void Cylinders::set(std::span<Cylinder const> cylinders)
{
    if (cylinders.size() > static_cast<std::size_t>(std::numeric_limits<Magnum::Int>::max()))
        throw std::length_error{"Too many cylinders for one GPU mesh."};
    instances_.setData(Corrade::Containers::ArrayView<const Cylinder>{cylinders.data(), cylinders.size()},
        BufferUsage::StreamDraw);
    count_ = cylinders.size();
    mesh_.setInstanceCount(static_cast<Magnum::Int>(count_));
}

void Cylinders::draw(Camera3D& camera, bool picking)
{
    if (count_) (picking ? *picking_shader_ : *shader_).render(mesh_, camera);
}

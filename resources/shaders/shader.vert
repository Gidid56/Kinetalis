layout(location = 0) in vec3 position_;
layout(location = 1) in float radius_;
layout(location = 2) in vec4 color_;
layout(location = 3) in uint index_;

uniform highp mat4 transformationMatrix_;
uniform highp mat4 projectionMatrix_;
uniform highp float scale_;
uniform highp float radiusScale_;
uniform int sliceAxis_;
uniform vec2 sliceRange_;

flat out highp vec4 viewPosition;
flat out highp float sphereRadius;
#ifdef PICKING
flat out uint objectId;
#else
flat out highp vec4 diffuseColor;
flat out highp vec3 eyeDirection;
#endif

void main()
{
    // Non-pickable annotation spheres retain their own radii.
    sphereRadius = radius_ * (index_ == 0u ? 1.0 : radiusScale_);
    if (sphereRadius <= 0.0 ||
        (sliceAxis_ >= 0 && (position_[sliceAxis_] < sliceRange_.x || position_[sliceAxis_] > sliceRange_.y))
#ifdef PICKING
        || index_ == 0u
#endif
        )
    {
        // Clip the point before rasterization, rather than discard its fragments.
        gl_Position = vec4(2.0, 2.0, 2.0, 1.0);
        gl_PointSize = 1.0;
        return;
    }
    viewPosition = transformationMatrix_ * vec4(position_, 1);
    gl_Position = projectionMatrix_ * viewPosition;
    gl_PointSize = max(1.0, scale_ * sphereRadius / gl_Position.w);
#ifdef PICKING
    objectId = index_;
#else
    diffuseColor = color_;
    eyeDirection = normalize(-viewPosition.xyz);
#endif
}

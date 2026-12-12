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
#endif

void main()
{
    viewPosition = transformationMatrix_ * vec4(position_, 1);
    // Non-pickable annotation spheres retain their own radii.
    sphereRadius = radius_ * (index_ == 0u ? 1.0 : radiusScale_);
    if (sliceAxis_ >= 0 && (position_[sliceAxis_] < sliceRange_.x || position_[sliceAxis_] > sliceRange_.y))
        sphereRadius = 0.0;
    gl_Position = projectionMatrix_ * viewPosition;
    gl_PointSize = max(1.0, scale_ * sphereRadius / gl_Position.w);
#ifdef PICKING
    objectId = index_;
#else
    diffuseColor = color_;
#endif
}

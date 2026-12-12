layout(location = 0) in vec3 position_;
layout(location = 1) in float radius_;
layout(location = 2) in vec4 color_;
layout(location = 3) in uint index_;

uniform highp mat4 transformationMatrix_;
uniform highp mat4 projectionMatrix_;
uniform highp float scale_;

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
    sphereRadius = radius_;
    gl_Position = projectionMatrix_ * viewPosition;
    gl_PointSize = scale_ * radius_ / gl_Position.w;
#ifdef PICKING
    objectId = index_;
#else
    diffuseColor = color_;
#endif
}

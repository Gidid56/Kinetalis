
flat in highp vec4 viewPosition;

flat in highp float sphereRadius;

uniform highp mat4 projectionMatrix_;
uniform highp vec3 ambientColor_;
uniform highp vec3 specularColor_;
uniform highp float lightIntensity_;
uniform highp float shininess_;
#ifdef PICKING
flat in uint objectId;
layout(location = 0) out uint fragmentId;
#else
flat in highp vec4 diffuseColor;
flat in highp vec3 eyeDirection;
out highp vec4 fragmentColor;

vec3 phongShading(vec3 normal)
{
	// The light is at the eye, so diffuse and specular use the same cosine.
	const float diffuse = max(dot(eyeDirection, normal), 0.0);
	const float specular = pow(diffuse, shininess_);

	return ambientColor_
		+ lightIntensity_ * diffuse * diffuseColor.rgb
		+ specular * specularColor_;
}


#endif

void main()
{
    highp vec3 sphereCoordinate;
    sphereCoordinate.xy = gl_PointCoord.xy * vec2(2, -2) + vec2(-1, 1);
    const highp float radius = dot(sphereCoordinate.xy, sphereCoordinate.xy);

    if (radius > 1.0) discard;

    sphereCoordinate.z = sqrt(1 - radius);
        
    const vec3 fragPosition = viewPosition.xyz + sphereRadius * sphereCoordinate;
    mat4 projectionMatrixTransposed = transpose(projectionMatrix_);
    float z = dot(vec4(fragPosition, 1), projectionMatrixTransposed[2]);
    float w = dot(vec4(fragPosition, 1), projectionMatrixTransposed[3]);

    gl_FragDepth = (gl_DepthRange.diff * z / w
        + gl_DepthRange.near + gl_DepthRange.far) / 2.0;
    
#ifdef PICKING
    fragmentId = objectId;
#else
    fragmentColor = vec4(phongShading(sphereCoordinate), diffuseColor.w);
#endif
}
#version 440

layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;

layout(std140, binding = 0) uniform Panel {
    mat4 qt_Matrix;
    float qt_Opacity;
    vec2 backdropSize;
    vec2 panelOffset;
    vec2 panelSize;
    float backdropScale;
    float cornerRadius;
    // Colours arrive premultiplied by their alpha.
    vec4 tint;
    vec4 edge;
    vec4 innerEdge;
};

layout(binding = 1) uniform sampler2D source;

float roundedDistance(vec2 position, vec2 size, float radius)
{
    vec2 corner = abs(position - size * .5) - size * .5 + radius;
    return length(max(corner, 0.0)) + min(max(corner.x, corner.y), 0.0) - radius;
}

void main()
{
    vec2 local = qt_TexCoord0 * panelSize;
    float distance = roundedDistance(local, panelSize, cornerRadius);
    float shape = 1.0 - smoothstep(-.5, .5, distance);

    // Blurred content directly under this panel, with a little more saturation
    // and contrast, then the neutral tint.
    vec2 uv = (panelOffset + local * backdropScale) / max(backdropSize, vec2(1.0));
    vec3 background = texture(source, clamp(uv, 0.0, 1.0)).rgb;
    float luma = dot(background, vec3(.2126, .7152, .0722));
    background = clamp(mix(vec3(luma), background, 1.16) * 1.05 - .025, 0.0, 1.0);
    vec3 glass = background * (1.0 - tint.a) + tint.rgb;

    // Stable monochrome grain, about one percent either way.
    float grain = fract(sin(dot(floor(local), vec2(12.9898, 78.233))) * 43758.5453);
    glass += (grain - .5) * .021;

    float border = 1.0 - smoothstep(.35, 1.15, abs(distance + .5));
    float inset = 1.0 - smoothstep(.28, 1.0, abs(distance + 1.75));
    glass = glass * (1.0 - edge.a * border) + edge.rgb * border;
    glass = glass * (1.0 - innerEdge.a * inset) + innerEdge.rgb * inset;
    fragColor = vec4(clamp(glass, 0.0, 1.0) * shape, shape) * qt_Opacity;
}

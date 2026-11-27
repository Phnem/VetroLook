#version 440

layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;

layout(std140, binding = 0) uniform Shape {
    mat4 qt_Matrix;
    float qt_Opacity;
    vec2 itemSize;
    float cornerRadius;
    vec2 cropScale;
};

layout(binding = 1) uniform sampler2D source;

void main()
{
    vec2 local = qt_TexCoord0 * itemSize;
    vec2 corner = abs(local - itemSize * .5) - itemSize * .5 + cornerRadius;
    float distance = length(max(corner, 0.0)) + min(max(corner.x, corner.y), 0.0) - cornerRadius;
    float shape = 1.0 - smoothstep(-.5, .5, distance);
    vec2 uv = (qt_TexCoord0 - .5) * cropScale + .5;
    fragColor = texture(source, uv) * shape * qt_Opacity;
}

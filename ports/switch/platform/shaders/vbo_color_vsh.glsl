#version 460

layout (location = 0) in vec4 inPosition;
layout (location = 1) in vec3 inColor;
layout (location = 0) out vec4 outColor;

void main()
{
    gl_Position = inPosition;
    outColor = vec4(inColor, 1.0);
}

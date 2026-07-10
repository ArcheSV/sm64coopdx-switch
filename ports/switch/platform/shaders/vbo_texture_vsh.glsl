#version 460

layout (location = 0) in vec4 inPosition;
layout (location = 1) in vec2 inTexCoord0;
layout (location = 2) in vec2 inTexCoord1;
layout (location = 3) in vec4 inFog;
layout (location = 4) in vec2 inLightMap;
layout (location = 5) in vec4 inInput1;
layout (location = 6) in vec4 inInput2;
layout (location = 7) in vec4 inInput3;
layout (location = 8) in vec4 inInput4;
layout (location = 9) in vec4 inInput5;
layout (location = 10) in vec4 inInput6;
layout (location = 11) in vec4 inInput7;
layout (location = 12) in vec4 inInput8;

layout (location = 0) out vec2 outTexCoord0;
layout (location = 1) out vec2 outTexCoord1;
layout (location = 2) out vec4 outFog;
layout (location = 3) out vec2 outLightMap;
layout (location = 4) out vec4 outInput1;
layout (location = 5) out vec4 outInput2;
layout (location = 6) out vec4 outInput3;
layout (location = 7) out vec4 outInput4;
layout (location = 8) out vec4 outInput5;
layout (location = 9) out vec4 outInput6;
layout (location = 10) out vec4 outInput7;
layout (location = 11) out vec4 outInput8;

void main()
{
    gl_Position = inPosition;
    outTexCoord0 = inTexCoord0;
    outTexCoord1 = inTexCoord1;
    outFog = inFog;
    outLightMap = inLightMap;
    outInput1 = inInput1;
    outInput2 = inInput2;
    outInput3 = inInput3;
    outInput4 = inInput4;
    outInput5 = inInput5;
    outInput6 = inInput6;
    outInput7 = inInput7;
    outInput8 = inInput8;
}

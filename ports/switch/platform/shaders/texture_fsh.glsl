#version 460

layout (location = 0) in vec2 inTexCoord0;
layout (location = 1) in vec2 inTexCoord1;
layout (location = 2) in vec4 inFog;
layout (location = 3) in vec2 inLightMap;
layout (location = 4) in vec4 inInput1;
layout (location = 5) in vec4 inInput2;
layout (location = 6) in vec4 inInput3;
layout (location = 7) in vec4 inInput4;
layout (location = 8) in vec4 inInput5;
layout (location = 9) in vec4 inInput6;
layout (location = 10) in vec4 inInput7;
layout (location = 11) in vec4 inInput8;
layout (location = 0) out vec4 outColor;

layout (binding = 0) uniform sampler2D texture0;
layout (binding = 1) uniform sampler2D texture1;

layout (std140, binding = 0) uniform CombinerState
{
    ivec4 commands[4];
    ivec4 options;
    ivec4 textureOptions;
    ivec4 effectOptions;
    vec4 lightMapColor;
    ivec4 shaderFlags0;
    ivec4 shaderFlags1;
    vec4 shaderValues0;
    vec4 shaderValues1;
    vec4 frame;
} state;

const int SHADER_0 = 0;
const int SHADER_INPUT_1 = 1;
const int SHADER_INPUT_2 = 2;
const int SHADER_INPUT_3 = 3;
const int SHADER_INPUT_4 = 4;
const int SHADER_INPUT_5 = 5;
const int SHADER_INPUT_6 = 6;
const int SHADER_INPUT_7 = 7;
const int SHADER_INPUT_8 = 8;
const int SHADER_TEXEL0 = 9;
const int SHADER_TEXEL0A = 10;
const int SHADER_TEXEL1 = 11;
const int SHADER_TEXEL1A = 12;
const int SHADER_1 = 13;
const int SHADER_COMBINED = 14;
const int SHADER_COMBINEDA = 15;
const int SHADER_NOISE = 16;

int commandAt(int index)
{
    return state.commands[index / 4][index % 4];
}

vec4 inputValue(int item, vec4 combined, vec4 texel0, vec4 texel1, float noise)
{
    if (item == SHADER_INPUT_1) return inInput1;
    if (item == SHADER_INPUT_2) return inInput2;
    if (item == SHADER_INPUT_3) return inInput3;
    if (item == SHADER_INPUT_4) return inInput4;
    if (item == SHADER_INPUT_5) return inInput5;
    if (item == SHADER_INPUT_6) return inInput6;
    if (item == SHADER_INPUT_7) return inInput7;
    if (item == SHADER_INPUT_8) return inInput8;
    if (item == SHADER_TEXEL0) return texel0;
    if (item == SHADER_TEXEL0A) return vec4(texel0.a);
    if (item == SHADER_TEXEL1) return texel1;
    if (item == SHADER_TEXEL1A) return vec4(texel1.a);
    if (item == SHADER_1) return vec4(1.0);
    if (item == SHADER_COMBINED) return combined;
    if (item == SHADER_COMBINEDA) return vec4(combined.a);
    if (item == SHADER_NOISE) return vec4(noise);
    return vec4(0.0);
}

vec3 evaluateRgb(int base, vec4 combined, vec4 texel0, vec4 texel1, float noise)
{
    vec3 a = inputValue(commandAt(base + 0), combined, texel0, texel1, noise).rgb;
    vec3 b = inputValue(commandAt(base + 1), combined, texel0, texel1, noise).rgb;
    vec3 c = inputValue(commandAt(base + 2), combined, texel0, texel1, noise).rgb;
    vec3 d = inputValue(commandAt(base + 3), combined, texel0, texel1, noise).rgb;
    return (a - b) * c + d;
}

float evaluateAlpha(int base, vec4 combined, vec4 texel0, vec4 texel1, float noise)
{
    float a = inputValue(commandAt(base + 4), combined, texel0, texel1, noise).a;
    float b = inputValue(commandAt(base + 5), combined, texel0, texel1, noise).a;
    float c = inputValue(commandAt(base + 6), combined, texel0, texel1, noise).a;
    float d = inputValue(commandAt(base + 7), combined, texel0, texel1, noise).a;
    return (a - b) * c + d;
}

float randomValue(vec3 value)
{
    float random = dot(sin(value), vec3(12.9898, 78.233, 37.719));
    return fract(sin(random) * 143758.5453);
}

vec3 rgbToHsv(vec3 color)
{
    vec4 k = vec4(0.0, -1.0 / 3.0, 2.0 / 3.0, -1.0);
    vec4 p = mix(vec4(color.bg, k.wz), vec4(color.gb, k.xy), step(color.b, color.g));
    vec4 q = mix(vec4(p.xyw, color.r), vec4(color.r, p.yzx), step(p.x, color.r));
    float d = q.x - min(q.w, q.y);
    float e = 1.0e-10;
    return vec3(abs(q.z + (q.w - q.y) / (6.0 * d + e)), d / (q.x + e), q.x);
}

vec3 hsvToRgb(vec3 color)
{
    vec3 p = abs(fract(color.xxx + vec3(0.0, 2.0 / 3.0, 1.0 / 3.0)) * 6.0 - 3.0);
    return color.z * mix(vec3(1.0), clamp(p - 1.0, 0.0, 1.0), color.y);
}

float dither4x4(vec2 position, float brightness)
{
    const float matrix[16] = float[16](
        0.0625, 0.5625, 0.1875, 0.6875,
        0.8125, 0.3125, 0.9375, 0.4375,
        0.25,   0.75,   0.125,  0.625,
        1.0,    0.5,    0.875,  0.375
    );
    int x = int(mod(position.x, 4.0));
    int y = int(mod(position.y, 4.0));
    return brightness < matrix[x + y * 4] ? 0.0 : 1.0;
}

void applyWorldEffects(inout vec4 texel)
{
    if (state.shaderFlags0.x == 1) {
        vec3 hsv = rgbToHsv(texel.rgb);
        hsv.x = fract(hsv.x + state.shaderValues0.x);
        texel.rgb = hsvToRgb(hsv);
    }
    if (state.shaderFlags0.y == 1) {
        vec3 intensity = vec3(dot(texel.rgb, vec3(0.2125, 0.7154, 0.0721)));
        texel.rgb = mix(intensity, texel.rgb, state.shaderValues0.y);
    }
    if (state.shaderFlags0.z == 1) texel.rgb *= state.shaderValues0.z;
    if (state.shaderFlags0.w == 1) texel.rgb = 0.5 + state.shaderValues0.w * (texel.rgb - 0.5);
    if (state.shaderFlags1.x == 1) texel.rgb *= state.shaderValues1.x;
    if (state.shaderFlags1.y == 1) {
        float brightness = dot(texel.rgb, vec3(0.299, 0.587, 0.114));
        texel.rgb *= dither4x4(gl_FragCoord.xy, brightness);
    }
    if (state.shaderFlags1.z == 1) {
        float levels = max(1.0, state.shaderValues1.z);
        texel.rgb = floor(texel.rgb * levels) / levels;
    }
    if (state.shaderFlags1.w == 1) {
        float scan = sin(gl_FragCoord.y * 1.5) * 0.04;
        texel.rgb -= scan * state.shaderValues1.w;
    }
}

void main()
{
    // Most CoopDX combiners do not use dither/noise. Avoid the two transcendental
    // operations for every fragment unless this shader variant actually needs it.
    float noise = 0.0;
    if (state.textureOptions.w != 0) {
        noise = floor(randomValue(floor(vec3(gl_FragCoord.xy, state.frame.x))) + 0.5);
    }
    vec4 texel0 = state.textureOptions.x != 0 ? texture(texture0, inTexCoord0) : vec4(1.0);
    vec2 texel1Coord = state.textureOptions.z != 0 ? inLightMap : inTexCoord1;
    vec4 texel1 = state.textureOptions.y != 0 ? texture(texture1, texel1Coord) : vec4(1.0);

    if (state.textureOptions.z != 0) {
        texel0.rgb *= state.lightMapColor.rgb;
        texel1.rgb = texel1.rgb * texel1.rgb + texel1.rgb;
    }

    vec4 combined = vec4(0.0);
    combined.rgb = evaluateRgb(0, combined, texel0, texel1, noise);
    combined.a = state.options.x != 0
        ? evaluateAlpha(0, combined, texel0, texel1, noise)
        : 1.0;

    if (state.options.w != 0) {
        vec4 firstCycle = combined;
        combined.rgb = evaluateRgb(8, firstCycle, texel0, texel1, noise);
        combined.a = state.options.x != 0
            ? evaluateAlpha(8, firstCycle, texel0, texel1, noise)
            : 1.0;
    }

    if (state.options.z != 0 && state.options.x != 0) {
        if (combined.a > 0.3) combined.a = 1.0;
        else discard;
    }

    if (state.effectOptions.x != 0) applyWorldEffects(combined);
    if (state.options.y != 0) combined.rgb = mix(combined.rgb, inFog.rgb, inFog.a);
    if (state.textureOptions.w != 0 && state.options.x != 0) combined.a *= noise;

    outColor = combined;
}

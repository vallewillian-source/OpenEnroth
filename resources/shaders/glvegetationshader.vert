#include "precision.glsl"

layout (location = 0) in vec2 vaCorner;
layout (location = 1) in vec3 vaPos;
layout (location = 2) in float vaHalfWidth;
layout (location = 3) in float vaHeight;
layout (location = 4) in float vaScale;
layout (location = 5) in vec2 vaAtlasOrigin;
layout (location = 6) in vec2 vaAtlasSize;
layout (location = 7) in float vaPaletteId;

out vec4 colour;
out vec2 texuv;
out float screenspace;
flat out int paletteid;

uniform mat4 projection;
uniform mat4 view;
uniform mat3 cameraRotation;
uniform vec3 cameraPos;
uniform vec2 viewportCenter;
uniform float viewPlaneDist;
uniform float nearClip;
uniform float farClip;
uniform float maxDistance;
uniform float fadeStart;
uniform float fogDensity;
uniform int maxTerrainDimming;
uniform int tintArmageddon;
uniform int tintNight;
uniform int tintUnderwater;
uniform vec3 underwaterColor;
uniform int lightCount;
uniform sampler2D lightData;

const int lightTextureWidth = 256;

int lightLevelAt(int baseLevel, vec3 pos) {
    int level = baseLevel;
    for (int i = 0; i < lightCount; i++) {
        vec4 entry = texelFetch(lightData, ivec2(i % lightTextureWidth, i / lightTextureWidth), 0);
        float radius = entry.w;
        float dx = abs(entry.x - pos.x);
        if (dx <= radius) {
            float dy = abs(entry.y - pos.y);
            if (dy <= radius) {
                float dz = abs(entry.z - pos.z);
                if (dz <= radius) {
                    uint ix = uint(int(dx));
                    uint iy = uint(int(dy));
                    uint iz = uint(int(dz));
                    uint lenSq = ix * ix + iy * iy + iz * iz;
                    uint approx = uint(sqrt(float(lenSq)));
                    while ((approx + 1u) * (approx + 1u) <= lenSq)
                        approx++;
                    while (approx * approx > lenSq)
                        approx--;
                    if (float(approx) < radius)
                        level += int(30.0 * float(approx) / radius) - 30;
                }
            }
        }
    }
    return clamp(level, 0, 31);
}

vec4 plantTint(int viewZ) {
    if (tintArmageddon != 0)
        return vec4(1.0, 0.0, 0.0, 1.0);
    if (tintNight != 0) {
        int dimming = clamp(8 * lightLevelAt(27, vaPos), 0, 216);
        float value = float(255 - dimming) / 255.0;
        return vec4(value, value, value, 1.0);
    }
    if (viewZ == 0)
        return vec4(1.0);
    int dimming = int(floor(fogDensity * 216.0 + 0.5));
    dimming = 8 * lightLevelAt(dimming >> 3, vaPos);
    dimming = clamp(dimming, 0, 216);
    if (dimming > 8 * maxTerrainDimming)
        dimming = 8 * maxTerrainDimming;
    if (tintUnderwater == 0) {
        float value = float(255 - dimming) / 255.0;
        return vec4(value, value, value, 1.0);
    }
    float factor = float(255 - dimming) * 0.0039215689;
    return vec4(floor(factor * underwaterColor + vec3(0.5)) / 255.0, 1.0);
}

void main() {
    vec3 viewspace = (vaPos - cameraPos) * cameraRotation;
    int viewZ = int(viewspace.x);
    float horizontalDx = vaPos.x - cameraPos.x;
    float horizontalDy = vaPos.y - cameraPos.y;
    float horizontalDist = sqrt(horizontalDx * horizontalDx + horizontalDy * horizontalDy);
    float growth = horizontalDist <= fadeStart ? 1.0 : (maxDistance - horizontalDist) / (maxDistance - fadeStart);
    if (viewspace.x < nearClip || viewspace.x > farClip || horizontalDist > maxDistance || growth <= 0.0) {
        gl_Position = vec4(2.0, 2.0, 2.0, 1.0);
        colour = vec4(1.0);
        texuv = vec2(0.0);
        screenspace = 0.0;
        paletteid = 0;
        return;
    }

    float viewFactor = viewPlaneDist / viewspace.x;
    vec2 screenPos = vec2(viewportCenter.x - viewFactor * viewspace.y,
                          viewportCenter.y - viewFactor * viewspace.z);
    float projFactor = vaScale * growth * viewPlaneDist / viewspace.x;
    float offsetX = (vaCorner.x * 2.0 - 1.0) * vaHalfWidth * projFactor;
    float offsetY = (vaCorner.y - 1.0) * vaHeight * projFactor;
    vec2 screenOut = screenPos + vec2(offsetX, offsetY);

    float oneon = 1.0 / (nearClip * 2.0);
    float oneof = 1.0 / farClip;
    float depth = (1.0 / float(viewZ) - oneon) / (oneof - oneon);

    gl_Position = projection * view * vec4(screenOut, depth, 1.0);
    colour = plantTint(viewZ);
    texuv = vaAtlasOrigin + clamp(vaCorner, vec2(0.01), vec2(0.99)) * vaAtlasSize;
    screenspace = length(viewspace);
    paletteid = int(vaPaletteId);
}

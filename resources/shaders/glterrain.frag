#include "precision.glsl"
#include "fog.glsl"
#include "lighting.glsl"
#include "water.glsl"

in vec4 vertexColour;
in vec2 texuv;
flat in float olayer;
in vec3 vsPos;
in vec3 vsNorm;
flat in int vsAttrib;
in vec4 viewspace;
in float vsShoreDist;

out vec4 FragColour;

uniform Sunlight sun;
uniform vec3 CameraPos;
uniform float gamma;
uniform float waterTime;

#define num_point_lights 20
uniform PointLight fspointlights[num_point_lights];
uniform int numPointLights;

uniform sampler2DArray textureArray1;
uniform sampler2DArray textureArray2;
uniform FogParam fog;

float shoreTileAlpha(vec2 uv, int unit, float layer) {
    if (unit == 2)
        return texture(textureArray2, vec3(uv, layer)).a;
    return texture(textureArray1, vec3(uv, layer)).a;
}

void main() {
    bool waterCell = (vsAttrib & 0x1) > 0;
    vec3 fragviewdir = normalize(CameraPos - vsPos);

    vec4 fragcol = vec4(1.0);
    bool waterSurface = waterCell;
    if (!waterCell) {
        // get normal texture at point, second tile unit is selected by bits 8..10 of vsAttrib
        if (((vsAttrib >> 8) & 7) == 2)
            fragcol = texture(textureArray2, vec3(texuv.x,texuv.y,olayer));
        else
            fragcol = texture(textureArray1, vec3(texuv.x,texuv.y,olayer));

        // water pixels painted into shore tiles
        if (fragcol.a == 0.0)
            waterSurface = true;
    }

    vec3 clamps;
    float outAlpha = vertexColour.a;
    if (waterSurface) {
        float distCells = vsShoreDist;
        vec3 V = fragviewdir;
        vec3 N = waterNormal(vsPos.xy, waterTime, distCells);
        float ndv = dot(N, V);
        float facing = max(ndv, 0.0);

        float deepMix = smoothstep(0.0, 5.5, distCells);
        vec3 waterBase = mix(WATER_SHALLOW_COLOR, WATER_DEEP_COLOR, deepMix);
        float variation = sin(vsPos.x * 0.0017 + vsPos.y * 0.0011 + waterTime * 0.04)
                        * sin(vsPos.y * 0.0023 - vsPos.x * 0.0009 - waterTime * 0.03);
        waterBase *= 1.0 + 0.06 * variation * deepMix;

        vec3 light = CalcSunLight(sun, N, V, vec3(1.0));
        light = clamp(light, 0.0, 0.85);
        if (numPointLights > 0)
            light += CalcPointLight(fspointlights[0], N, vsPos, V);
        for (int i = 1; i < numPointLights; i++) {
            if (fspointlights[i].type == 1.0)
                light += CalcPointLight(fspointlights[i], N, vsPos, V);
        }

        vec3 waterColor = waterBase * light;

        for (int i = 1; i < numPointLights; i++) {
            if (fspointlights[i].type == 2.0)
                waterColor += CalcPointLight(fspointlights[i], N, vsPos, V);
        }

        // Fresnel reflection of the sky, skipped when the surface is seen from below
        float fresnel = 0.0;
        if (ndv > 0.0)
            fresnel = WATER_FRESNEL_F0 + (1.0 - WATER_FRESNEL_F0) * pow(1.0 - facing, 5.0);
        waterColor = mix(waterColor, fog.color, clamp(fresnel, 0.0, WATER_FRESNEL_MAX));

        float foam = 0.0;
        if (waterCell) {
            if (distCells < 1.8)
                foam = coastFoam(vsPos.xy, waterTime, distCells);
        } else {
            int unit = (vsAttrib >> 8) & 7;
            float landNear = shoreTileAlpha(texuv + vec2(0.045, 0.0), unit, olayer)
                           + shoreTileAlpha(texuv - vec2(0.045, 0.0), unit, olayer)
                           + shoreTileAlpha(texuv + vec2(0.0, 0.045), unit, olayer)
                           + shoreTileAlpha(texuv - vec2(0.0, 0.045), unit, olayer);
            float landFar = shoreTileAlpha(texuv + vec2(0.12, 0.0), unit, olayer)
                          + shoreTileAlpha(texuv - vec2(0.12, 0.0), unit, olayer)
                          + shoreTileAlpha(texuv + vec2(0.0, 0.12), unit, olayer)
                          + shoreTileAlpha(texuv - vec2(0.0, 0.12), unit, olayer);
            float shoreMask = clamp(landNear * 0.45 + landFar * 0.22, 0.0, 1.0);
            foam = shoreTileFoam(vsPos.xy, waterTime, shoreMask);
        }

        vec3 foamColor = WATER_FOAM_COLOR * clamp(sun.ambient + sun.diffuse * 0.55, 0.0, 0.85);
        waterColor = mix(waterColor, foamColor, foam);

        // Blinn-Phong sun glint, only above the surface
        float spec = 0.0;
        if (ndv > 0.0) {
            vec3 L = normalize(sun.direction);
            vec3 H = normalize(L + V);
            spec = pow(max(dot(N, H), 0.0), WATER_SPECULAR_EXPONENT) * WATER_SPECULAR_INTENSITY * max(L.z, 0.0);
        }
        waterColor += WATER_SPECULAR_COLOR * sun.diffuse * spec;

        clamps = clamp(waterColor, 0.0, 1.0);

        if (waterCell) {
            float shallowAlpha = mix(WATER_SHALLOW_ALPHA, 1.0, smoothstep(0.0, 3.5, distCells));
            outAlpha = max(shallowAlpha, foam * 0.92);
        }
    } else {
        vec3 fragnorm = normalize(vsNorm);

        // apply sun
        vec3 result = CalcSunLight(sun, fragnorm, fragviewdir, vec3(1));
        result = clamp(result, 0.0, 0.85);

        // stack torchlight if any
        if (numPointLights > 0)
            result += CalcPointLight(fspointlights[0], fragnorm, vsPos, fragviewdir);

        // stack stationary lights
        for(int i = 1; i < numPointLights; i++) {
            if (fspointlights[i].type == 1.0)
                result += CalcPointLight(fspointlights[i], fragnorm, vsPos, fragviewdir);
        }

        result *= fragcol.rgb;

        // stack mobile lights
        for(int i = 1; i < numPointLights; i++) {
            if (fspointlights[i].type == 2.0)
                result += CalcPointLight(fspointlights[i], fragnorm, vsPos, fragviewdir);
        }

        clamps = result;
    }

    float dist = length(viewspace);
    float alpha = getFogAlpha(fog, dist);

    float fograt = getFogRatio(fog, dist);
    FragColour = mix(vec4(clamps, outAlpha), vec4(fog.color, alpha), fograt);
    FragColour.rgb = pow(FragColour.rgb, vec3(1.0/gamma));
}

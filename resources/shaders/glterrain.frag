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

// Ground detail splatting.
uniform int groundEnabled;
uniform vec2 groundOrigin;
uniform vec2 groundSize;
uniform float groundCell;
uniform float groundTileUnits[5];
uniform sampler2D groundSplat;
uniform sampler2D groundGravel;
uniform sampler2DArray groundAlbedo;
uniform sampler2DArray groundNormal;

float shoreTileAlpha(vec2 uv, int unit, float layer) {
    if (unit == 2)
        return texture(textureArray2, vec3(uv, layer)).a;
    return texture(textureArray1, vec3(uv, layer)).a;
}

float groundHash12(vec2 p) {
    vec3 p3 = fract(vec3(p.xyx) * 0.1031);
    p3 += dot(p3, p3.yzx + 33.33);
    return fract((p3.x + p3.y) * p3.z);
}

float groundNoise(vec2 p) {
    vec2 i = floor(p);
    vec2 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    float a = groundHash12(i);
    float b = groundHash12(i + vec2(1.0, 0.0));
    float c = groundHash12(i + vec2(0.0, 1.0));
    float d = groundHash12(i + vec2(1.0, 1.0));
    return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
}

float groundFbm(vec2 p) {
    return 0.60 * groundNoise(p) +
           0.30 * groundNoise(p * 2.03 + vec2(17.3, 9.1)) +
           0.10 * groundNoise(p * 4.11 + vec2(3.7, 21.4));
}

uint groundHashU(uint x) {
    x ^= x >> 16;
    x *= 0x7feb352du;
    x ^= x >> 15;
    x *= 0x846ca68bu;
    x ^= x >> 16;
    return x;
}

struct GroundXform {
    mat2 rot;
    vec2 offset;
};

GroundXform groundCellTransform(ivec2 cell) {
    uint h = groundHashU(uint(cell.x) * 1597334677u ^ groundHashU(uint(cell.y) + 3812015801u));
    float h0 = float(h & 0xFFFFu) / 65535.0;
    float h1 = float((h >> 16) & 0xFFFFu) / 65535.0;
    uint h2 = groundHashU(h + 0x9e3779b9u);
    float angle = float(h2) / 4294967295.0 * 6.2831853;
    float c = cos(angle);
    float s = sin(angle);
    float flip = ((h2 >> 3) & 1u) != 0u ? -1.0 : 1.0;
    GroundXform xf;
    xf.rot = mat2(c * flip, s * flip, -s, c);
    xf.offset = vec2(h0, h1) * 16.0;
    return xf;
}

// Samples albedo (RGB) and roughness (A) from groundAlbedo, normal XY from groundNormal and maps the normal into
// a world-space perturbation using the terrain tangent frame.
void groundSampleLayer(int layer, vec2 worldPos, mat2 rot, vec2 offset, float tileUnits,
                       vec3 T0, vec3 B0, out vec3 albedo, out float roughness, out vec3 pert) {
    vec2 uv = (rot * worldPos) / tileUnits + offset;
    vec4 a = texture(groundAlbedo, vec3(uv, float(layer)));
    vec3 n = texture(groundNormal, vec3(uv, float(layer))).xyz * 2.0 - 1.0;
    vec3 Tu = T0 * rot[0][0] + B0 * rot[0][1];
    vec3 Tv = T0 * rot[1][0] + B0 * rot[1][1];
    albedo = a.rgb;
    roughness = a.a;
    pert = Tu * n.x + Tv * n.y;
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
        bool groundValid = false;
        vec3 groundAlbedoAvg = vec3(0.0);
        float groundRoughAvg = 1.0;

        if (groundEnabled != 0) {
            vec2 rel = (vsPos.xy - groundOrigin) / groundSize;
            if (rel.x > 0.0 && rel.x < 1.0 && rel.y > 0.0 && rel.y < 1.0) {
                vec2 cruv = vec2(rel.x, 1.0 - rel.y);
                vec4 splat = texture(groundSplat, cruv);
                float gravel = texture(groundGravel, cruv).r;
                float weights[5];
                weights[0] = splat.r;
                weights[1] = splat.g;
                weights[2] = splat.b;
                weights[3] = splat.a;
                weights[4] = gravel;
                float sumW = splat.r + splat.g + splat.b + splat.a + gravel;
                if (sumW > 0.03) {
                    vec3 N0 = fragnorm;
                    vec3 T0 = normalize(vec3(1.0, 0.0, 0.0) - N0 * N0.x);
                    vec3 B0 = cross(N0, T0);

                    vec2 wp = vsPos.xy;
                    float macroW = 0.30 + 0.14 * groundNoise(wp / 1500.0);
                    float wet = smoothstep(0.25, 0.85, groundFbm(wp / 2300.0 + vec2(3.1, 7.4)));
                    float lumaVar = 0.94 + 0.10 * groundFbm(wp / 900.0 + vec2(11.0, 2.0));

                    vec2 cellPos = wp / groundCell;
                    ivec2 cell = ivec2(floor(cellPos));
                    vec2 inCell = (cellPos - vec2(cell)) * groundCell;
                    float band = 80.0;
                    float dx = min(inCell.x, groundCell - inCell.x);
                    float dy = min(inCell.y, groundCell - inCell.y);
                    float edgeDist = min(dx, dy);
                    GroundXform xa = groundCellTransform(cell);
                    GroundXform xb = xa;
                    float blendB = 0.0;
                    if (edgeDist < band) {
                        ivec2 ncell = cell;
                        if (dx < dy)
                            ncell.x += (inCell.x < groundCell * 0.5) ? -1 : 1;
                        else
                            ncell.y += (inCell.y < groundCell * 0.5) ? -1 : 1;
                        xb = groundCellTransform(ncell);
                        blendB = 1.0 - smoothstep(0.0, band, edgeDist);
                    }

                    vec3 albAcc = vec3(0.0);
                    float roughAcc = 0.0;
                    vec3 pertAcc = vec3(0.0);
                    for (int i = 0; i < 5; ++i) {
                        float w = weights[i];
                        if (w <= 0.004)
                            continue;
                        float tile = groundTileUnits[i];
                        vec3 aA;
                        float rA;
                        vec3 pA;
                        groundSampleLayer(i, wp, xa.rot, xa.offset, tile, T0, B0, aA, rA, pA);
                        vec3 a = aA;
                        float r = rA;
                        vec3 p = pA;
                        if (blendB > 0.001) {
                            vec3 aB;
                            float rB;
                            vec3 pB;
                            groundSampleLayer(i, wp, xb.rot, xb.offset, tile, T0, B0, aB, rB, pB);
                            a = mix(a, aB, blendB);
                            r = mix(r, rB, blendB);
                            p = mix(p, pB, blendB);
                        }
                        float ma = 0.65 + float(i) * 1.07;
                        float mc = cos(ma);
                        float ms = sin(ma);
                        mat2 mrot = mat2(mc, ms, -ms, mc);
                        vec2 moff = xa.offset * 0.37 + vec2(0.31 + 0.17 * float(i), 0.57);
                        vec3 am;
                        float rm;
                        vec3 pm;
                        groundSampleLayer(i, wp, mrot, moff, tile * 2.72, T0, B0, am, rm, pm);
                        a = mix(a, am, macroW);
                        r = mix(r, rm, macroW);
                        p = mix(p, pm, macroW);
                        albAcc += w * a;
                        roughAcc += w * r;
                        pertAcc += w * p;
                    }

                    vec3 alb = albAcc / sumW;
                    alb *= (1.0 - 0.16 * wet) * lumaVar;
                    alb *= mix(vec3(1.04, 1.02, 0.98), vec3(0.96, 0.98, 1.00), wet);
                    float rough = clamp((roughAcc / sumW) * mix(1.0, 0.72, wet), 0.02, 1.0);
                    vec3 mapped = normalize(N0 + (pertAcc / sumW) * 0.85);
                    if (dot(mapped, mapped) > 1e-12)
                        fragnorm = mapped;
                    groundAlbedoAvg = alb;
                    groundRoughAvg = rough;
                    groundValid = true;
                }
            }
        }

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

        if (groundValid)
            result *= groundAlbedoAvg;
        else
            result *= fragcol.rgb;

        // stack mobile lights
        for(int i = 1; i < numPointLights; i++) {
            if (fspointlights[i].type == 2.0)
                result += CalcPointLight(fspointlights[i], fragnorm, vsPos, fragviewdir);
        }

        if (groundValid) {
            // Sun glint driven by the material roughness. Zero at night because sun.diffuse is zero.
            vec3 lightDir = normalize(sun.direction);
            vec3 halfDir = normalize(lightDir + fragviewdir);
            float shininess = mix(256.0, 8.0, groundRoughAvg);
            float strength = mix(0.40, 0.02, groundRoughAvg);
            float spec = pow(max(dot(fragnorm, halfDir), 0.0), shininess) * strength * max(dot(fragnorm, lightDir), 0.0);
            result += sun.diffuse * spec;
        }

        clamps = result;
    }

    float dist = length(viewspace);
    float alpha = getFogAlpha(fog, dist);

    float fograt = getFogRatio(fog, dist);
    FragColour = mix(vec4(clamps, outAlpha), vec4(fog.color, alpha), fograt);
    FragColour.rgb = pow(FragColour.rgb, vec3(1.0/gamma));
}

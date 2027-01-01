#include "precision.glsl"
#include "fog.glsl"
#include "lighting.glsl"

in vec3 vsPos;
in vec3 vsNorm;
in vec2 texuv;
in vec4 viewspace;

out vec4 FragColour;

uniform Sunlight sun;
uniform vec3 CameraPos;
uniform float gamma;
uniform FogParam fog;

uniform sampler2D colorMap;
uniform sampler2D normalMap;
uniform sampler2D roughnessMap;

// Builds a tangent frame from screen-space derivatives, so the mesh needs no tangent attribute.
mat3 cotangentFrame(vec3 normal, vec3 position, vec2 uv) {
    vec3 dp1 = dFdx(position);
    vec3 dp2 = dFdy(position);
    vec2 duv1 = dFdx(uv);
    vec2 duv2 = dFdy(uv);

    vec3 dp2perp = cross(dp2, normal);
    vec3 dp1perp = cross(normal, dp1);
    vec3 tangent = dp2perp * duv1.x + dp1perp * duv2.x;
    // Textures are uploaded unflipped, so v grows down the image and the green normal channel points along -v.
    vec3 bitangent = -(dp2perp * duv1.y + dp1perp * duv2.y);

    float lengthSq = max(dot(tangent, tangent), dot(bitangent, bitangent));
    float scale = lengthSq > 1e-20 ? inversesqrt(lengthSq) : 0.0;
    return mat3(tangent * scale, bitangent * scale, normal);
}

void main() {
    vec4 albedo = texture(colorMap, texuv);

    vec3 fragnorm = normalize(vsNorm);
    vec3 tangentNorm = texture(normalMap, texuv).xyz * 2.0 - 1.0;
    vec3 mappedNorm = cotangentFrame(fragnorm, vsPos, texuv) * tangentNorm;
    if (dot(mappedNorm, mappedNorm) > 1e-12)
        fragnorm = normalize(mappedNorm);

    float roughness = clamp(texture(roughnessMap, texuv).g, 0.02, 1.0);
    vec3 fragviewdir = normalize(CameraPos - vsPos);
    vec3 lightDir = normalize(sun.direction);

    // Diffuse term matches the outdoor building shader. Roughness only drives the specular term.
    Sunlight diffuseSun = sun;
    diffuseSun.specular = vec3(0.0);
    vec3 result = CalcSunLight(diffuseSun, fragnorm, fragviewdir, vec3(1.0));

    float shininess = mix(256.0, 8.0, roughness);
    float specStrength = mix(1.0, 0.05, roughness);
    vec3 reflectDir = reflect(-lightDir, fragnorm);
    float spec = pow(max(dot(fragviewdir, reflectDir), 0.0), shininess) * specStrength;
    result += sun.specular * spec * max(dot(fragnorm, lightDir), 0.0);

    result = clamp(result, 0.0, 0.85) * albedo.rgb;

    float dist = length(viewspace.xyz);
    float fograt = getFogRatio(fog, dist);
    float alpha = getFogAlpha(fog, dist);
    FragColour = mix(vec4(result, albedo.a), vec4(fog.color, alpha), fograt);
    FragColour.rgb = pow(FragColour.rgb, vec3(1.0 / gamma));
}

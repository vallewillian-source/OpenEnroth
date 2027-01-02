#include "precision.glsl"
#include "fog.glsl"
#include "lighting.glsl"

in vec3 vsPos;
in vec3 vsNorm;
in vec2 texuv;
in float vsLayer;
in float vsOpacity;
in vec4 viewspace;

out vec4 FragColour;

uniform Sunlight sun;
uniform vec3 CameraPos;
uniform float gamma;
uniform FogParam fog;

#define num_point_lights 20
uniform PointLight fspointlights[num_point_lights];
uniform int numPointLights;

uniform sampler2DArray decalArray;

void main() {
    vec4 mark = texture(decalArray, vec3(texuv, vsLayer));
    float alpha = clamp(mark.a * vsOpacity, 0.0, 1.0);
    if (alpha < 0.004)
        discard;

    vec3 fragnorm = normalize(vsNorm);
    vec3 fragviewdir = normalize(CameraPos - vsPos);

    vec3 result = CalcSunLight(sun, fragnorm, fragviewdir, vec3(1));
    result = clamp(result, 0.0, 0.85);
    if (numPointLights > 0)
        result += CalcPointLight(fspointlights[0], fragnorm, vsPos, fragviewdir);
    for (int i = 1; i < numPointLights; i++) {
        if (fspointlights[i].type == 1.0)
            result += CalcPointLight(fspointlights[i], fragnorm, vsPos, fragviewdir);
    }

    vec3 markColor = mark.rgb * result;

    for (int i = 1; i < numPointLights; i++) {
        if (fspointlights[i].type == 2.0)
            markColor += CalcPointLight(fspointlights[i], fragnorm, vsPos, fragviewdir);
    }

    float dist = length(viewspace);
    float fograt = getFogRatio(fog, dist);
    float fogalpha = getFogAlpha(fog, dist);
    FragColour = mix(vec4(markColor, alpha), vec4(fog.color, fogalpha), fograt);
    FragColour.rgb = pow(FragColour.rgb, vec3(1.0 / gamma));
}

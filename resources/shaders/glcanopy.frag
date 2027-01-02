#include "precision.glsl"
#include "fog.glsl"
#include "lighting.glsl"

in vec3 vsPos;
in vec3 vsNorm;
in vec2 texuv;
in vec4 viewspace;

out vec4 FragColour;

uniform sampler2D canopyTexture;
uniform Sunlight sun;
uniform vec3 CameraPos;
uniform float gamma;
uniform FogParam fog;
uniform float fadeStart;
uniform float fadeEnd;

// Ordered dither for the fade between individual plants and the canopy shell.
float bayer4(ivec2 p) {
    int x = p.x & 3;
    int y = p.y & 3;
    const float pattern[16] = float[16](
        0.0, 8.0, 2.0, 10.0,
        12.0, 4.0, 14.0, 6.0,
        3.0, 11.0, 1.0, 9.0,
        15.0, 7.0, 13.0, 5.0
    );
    return (pattern[x + y * 4] + 0.5) / 16.0;
}

void main() {
    vec4 texel = texture(canopyTexture, texuv);
    if (texel.a < 0.5)
        discard;

    // Horizontal camera distance, matching the range that fades the plants.
    vec2 cameraDelta = vsPos.xy - CameraPos.xy;
    float horizontal = length(cameraDelta);
    float fade = clamp((horizontal - fadeStart) / max(fadeEnd - fadeStart, 1.0), 0.0, 1.0);
    if (bayer4(ivec2(gl_FragCoord.xy)) >= fade)
        discard;

    vec3 fragnorm = normalize(vsNorm);
    vec3 fragviewdir = normalize(CameraPos - vsPos);
    vec3 light = clamp(CalcSunLight(sun, fragnorm, fragviewdir, vec3(1.0)), 0.0, 0.85);
    vec3 color = light * texel.rgb;

    float dist = length(viewspace.xyz);
    float fogRatio = getFogRatio(fog, dist);
    float fogAlpha = getFogAlpha(fog, dist);
    FragColour = mix(vec4(color, 1.0), vec4(fog.color, fogAlpha), fogRatio);
    FragColour.rgb = pow(FragColour.rgb, vec3(1.0 / gamma));
}

// Procedural water waves and foam shared by the terrain and water passes.

// Wave layers in world units (1 unit is 1 cm, one terrain cell is 512 units). Amplitudes add up to about 8 units.
const vec2 WATER_DIR1 = vec2(0.8601, 0.5101);
const vec2 WATER_DIR2 = vec2(-0.3401, 0.9404);
const vec2 WATER_DIR3 = vec2(0.4191, -0.9080);
const float WATER_K1 = 0.0082677;
const float WATER_K2 = 0.016110;
const float WATER_K3 = 0.029918;
const float WATER_W1 = 2.8480;
const float WATER_W2 = 3.9754;
const float WATER_W3 = 5.4175;
const float WATER_A1 = 4.6;
const float WATER_A2 = 2.4;
const float WATER_A3 = 1.2;

// Palette for a closed tropical bay: olive-green open water, sandy shallows and warm off-white foam.
const vec3 WATER_DEEP_COLOR = vec3(0.145, 0.215, 0.160);
const vec3 WATER_SHALLOW_COLOR = vec3(0.400, 0.430, 0.310);
const vec3 WATER_FOAM_COLOR = vec3(0.800, 0.820, 0.780);
const vec3 WATER_SPECULAR_COLOR = vec3(1.000, 0.970, 0.900);

const float WATER_FRESNEL_F0 = 0.03;
const float WATER_FRESNEL_MAX = 0.75;
const float WATER_SPECULAR_EXPONENT = 180.0;
const float WATER_SPECULAR_INTENSITY = 1.25;
const float WATER_SHALLOW_ALPHA = 0.62;

// Distance in cells below which waves fade at the coast.
float waterWaveDamp(float distCells) {
    return smoothstep(0.25, 2.5, distCells);
}

// Wave height in engine units (cm) at world position p and time t in seconds.
float waterHeight(vec2 p, float t) {
    return WATER_A1 * sin(dot(WATER_DIR1, p) * WATER_K1 - WATER_W1 * t)
         + WATER_A2 * sin(dot(WATER_DIR2, p) * WATER_K2 - WATER_W2 * t)
         + WATER_A3 * sin(dot(WATER_DIR3, p) * WATER_K3 - WATER_W3 * t);
}

float waterHash(vec2 p) {
    vec3 p3 = fract(vec3(p.xyx) * 0.1031);
    p3 += vec3(dot(p3, p3.yzx + vec3(33.33)));
    return fract((p3.x + p3.y) * p3.z);
}

float waterNoise(vec2 p) {
    vec2 i = floor(p);
    vec2 f = fract(p);
    vec2 u = f * f * (3.0 - 2.0 * f);
    return mix(mix(waterHash(i), waterHash(i + vec2(1.0, 0.0)), u.x),
               mix(waterHash(i + vec2(0.0, 1.0)), waterHash(i + vec2(1.0, 1.0)), u.x), u.y);
}

// Slope contribution of a wind-driven value noise field.
vec2 waterRippleSlope(vec2 p, float t) {
    vec2 q = mat2(0.8, 0.6, -0.6, 0.8) * (p + WATER_DIR1 * (t * 28.0)) * 0.011;
    float n0 = waterNoise(q);
    float nx = waterNoise(q + vec2(0.6, 0.0));
    float ny = waterNoise(q + vec2(0.0, 0.6));
    return vec2(nx - n0, ny - n0) * 0.55;
}

vec3 waterNormal(vec2 p, float t, float distCells) {
    vec2 slope =
        WATER_DIR1 * (WATER_A1 * WATER_K1 * cos(dot(WATER_DIR1, p) * WATER_K1 - WATER_W1 * t)) +
        WATER_DIR2 * (WATER_A2 * WATER_K2 * cos(dot(WATER_DIR2, p) * WATER_K2 - WATER_W2 * t)) +
        WATER_DIR3 * (WATER_A3 * WATER_K3 * cos(dot(WATER_DIR3, p) * WATER_K3 - WATER_W3 * t));
    slope *= mix(0.25, 1.0, waterWaveDamp(distCells));
    slope += waterRippleSlope(p, t);
    return normalize(vec3(-slope, 1.0));
}

float waterSwash(vec2 p, float t) {
    return 0.5 + 0.5 * sin(t * 0.75 + (waterNoise(p * 0.0035) - 0.5) * 3.0);
}

float waterFoamBreakup(vec2 p, float t) {
    return waterNoise(p * 0.045 + vec2(t * 0.22, -t * 0.13));
}

// Swash foam for water cells near the coast, fading out as cell distance grows.
float coastFoam(vec2 p, float t, float distCells) {
    float swash = waterSwash(p, t);
    float band = 1.0 - smoothstep(0.2 + 0.35 * swash, 0.95 + 0.6 * swash, distCells);
    float breakup = waterFoamBreakup(p, t);
    return clamp(band * smoothstep(0.33, 0.78, breakup * 0.75 + band * 0.42), 0.0, 1.0);
}

// Foam for water pixels painted inside shore tiles, driven by proximity to the opaque land pixels.
float shoreTileFoam(vec2 p, float t, float shoreMask) {
    float swash = waterSwash(p, t);
    float cover = clamp(shoreMask * (1.1 + 0.6 * swash), 0.0, 1.0);
    float breakup = waterFoamBreakup(p, t);
    return clamp(cover * smoothstep(0.33, 0.78, breakup * 0.75 + cover * 0.42), 0.0, 1.0);
}

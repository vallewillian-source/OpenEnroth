#pragma once

#include <array>

#include <glm/glm.hpp>

#include "Library/Color/Colorf.h"
#include "Library/Geometry/Vec.h"

class OpenGLShader;

struct FogUniforms {
    Colorf color;
    float weakDensity = 0;
    float strongDensity = 0;
    float weakDistance = 0;
    float strongDistance = 0;
    float clipDistance = 0;

    void submit(const OpenGLShader &shader, bool decal = false) const;
};

struct LineVertex {
    Vec2f pos;
    Colorf color;
};

struct LineUniforms {
    glm::mat4 projection = {};
    glm::mat4 view = {};

    void submit(const OpenGLShader &shader) const;
};

struct ForcePerVertex {
    Vec3f pos;
    float w = 0;
    Vec2f texuv;
    float texw = 0;
    float screenspace = 0;
    Colorf color;
    float texid = 0;
};

struct ForcePerUniforms {
    glm::mat4 projection = {};
    glm::mat4 view = {};
    FogUniforms fog;
    int texture0 = 0;

    void submit(const OpenGLShader &shader) const;
};

struct TwoDVertex {
    Vec3f pos;
    Vec2f texuv;
    Colorf color;
    float texid = 0;
    float paletteid = 0;
};

struct TwoDUniforms {
    glm::mat4 projection = {};
    glm::mat4 view = {};
    int paltex2D = 1;
    int texture0 = 0;

    void submit(const OpenGLShader &shader) const;
};

struct TextVertex {
    Vec3f pos;
    Vec2f texuv;
    std::array<Colorf, 4> colors; // One color per texture channel.
};

struct TextUniforms {
    glm::mat4 projection = {};
    glm::mat4 view = {};
    int texture0 = 0;

    void submit(const OpenGLShader &shader) const;
};

struct DecalVertex {
    Vec3f pos;
    Vec2f texuv;
    float texunit = 0;
    Colorf color;
};

struct DecalUniforms {
    glm::mat4 projection = {};
    glm::mat4 view = {};
    FogUniforms fog;
    float decalBias = 0.002f;
    int texture0 = 0;

    void submit(const OpenGLShader &shader) const;
};

struct BillboardVertex {
    Vec3f pos;
    Vec2f texuv;
    Colorf color;
    float screenspace = 0;
    float texid = 0;
    float blend = 0;
    float paletteId = 0;
};

struct BillboardUniforms {
    glm::mat4 projection = {};
    glm::mat4 view = {};
    FogUniforms fog;
    float gamma = 0;
    int paltex2D = 1;
    int texture0 = 0;

    void submit(const OpenGLShader &shader) const;
};

struct VegetationUniforms {
    glm::mat4 projection = {};
    glm::mat4 view = {};
    glm::mat3 cameraRotation = {};
    Vec3f cameraPos;
    Vec2f viewportCenter;
    float viewPlaneDist = 0;
    float nearClip = 0;
    float farClip = 0;
    float maxDistance = 0;
    float fadeStart = 0;
    FogUniforms fog;
    float gamma = 0;
    int paltex2D = 1;
    int texture0 = 0;
    int lightData = 2;
    int tintArmageddon = 0;
    int tintNight = 0;
    int tintUnderwater = 0;
    float fogDensity = 0;
    int maxTerrainDimming = 0;
    Vec3f underwaterColor;
    int lightCount = 0;

    void submit(const OpenGLShader &shader) const;
};

struct ShaderVertex {
    Vec3f pos;
    Vec2f texuv;
    float texturelayer = 0;
    Vec3f normal;
    float attribs = 0;
};

/**
 * Vertex of the subdivided water surface. The vertex shader reads only pos and attribs, the other input
 * locations stay disabled and keep their default values.
 */
struct TerrainWaterVertex {
    Vec3f pos;
    float attribs = 0;
};

struct PointLightUniform {
    float type = 0; // 0 = unused, 1 = stationary, 2 = mobile
    Vec3f position;
    Colorf ambient;
    Colorf diffuse;
    Colorf specular;
    float radius = 0;
};

struct SunLightUniform {
    Vec3f direction;
    Colorf ambient;
    Colorf diffuse;
    Colorf specular;
};

struct TerrainUniforms {
    glm::mat4 projection = {};
    glm::mat4 view = {};
    Vec3f cameraPos;
    FogUniforms fog;
    float gamma = 0;
    float waterTime = 0;
    int textureArray1 = 1;
    int textureArray2 = 2;

    int groundEnabled = 0;
    Vec2f groundOrigin; // South-west corner of the splat rectangle in world units.
    Vec2f groundSize; // Splat rectangle size in world units.
    float groundCell = 640.0f; // Repetition breaking cell size in world units.
    std::array<float, 5> groundTileUnits = {400.0f, 400.0f, 400.0f, 400.0f, 300.0f};
    int groundSplat = 8;
    int groundGravel = 9;
    int groundAlbedo = 10;
    int groundNormal = 11;

    SunLightUniform sun;
    std::array<PointLightUniform, 20> pointLights;
    int numPointLights = 0;

    void submit(const OpenGLShader &shader) const;
};

/**
 * Vertex of a projected ground decal mesh.
 */
struct GroundDecalVertex {
    Vec3f pos;
    Vec3f normal;
    Vec2f texuv;
    float layer = 0;
    float opacity = 1;
};

/**
 * Uniforms of the ground decal shader.
 */
struct GroundDecalUniforms {
    glm::mat4 projection = {};
    glm::mat4 view = {};
    Vec3f cameraPos;
    FogUniforms fog;
    float gamma = 0;
    int decalArray = 12;

    SunLightUniform sun;
    std::array<PointLightUniform, 20> pointLights;
    int numPointLights = 0;

    void submit(const OpenGLShader &shader) const;
};

struct CanopyUniforms {
    glm::mat4 projection = {};
    glm::mat4 view = {};
    Vec3f cameraPos;
    FogUniforms fog;
    float gamma = 0;
    SunLightUniform sun;
    float fadeStart = 0;
    float fadeEnd = 0;
    int texture0 = 0;

    void submit(const OpenGLShader &shader) const;
};

struct OutBuildUniforms {
    glm::mat4 projection = {};
    glm::mat4 view = {};
    Vec3f cameraPos;
    FogUniforms fog;
    float gamma = 0;
    int waterframe = 0;
    int flowtimer = 0;
    int flowtimerms = 0;
    int textureArray0 = 0;
    int watertiles = 1;

    SunLightUniform sun;
    std::array<PointLightUniform, 20> pointLights;
    int numPointLights = 0;

    void submit(const OpenGLShader &shader) const;
};

struct BSPUniforms {
    glm::mat4 projection = {};
    glm::mat4 view = {};
    Vec3f cameraPos;
    float gamma = 0;
    int waterframe = 0;
    int flowtimer = 0;
    int flowtimerms = 0;
    int textureArray0 = 0;

    SunLightUniform sun;
    std::array<PointLightUniform, 40> pointLights;
    int numPointLights = 0;

    void submit(const OpenGLShader &shader) const;
};

#pragma once

#include <string>
#include <string_view>
#include <vector>

#include <glad/gl.h> // NOLINT: this is not a C system include.
#include <glm/glm.hpp>

#include "Engine/ModHooks/StaticModelSource.h"
#include "Library/Geometry/Vec.h"

#include "OpenGLShader.h"
#include "OpenGLVertexBuffer.h"

struct FogUniforms;
struct SunLightUniform;

/**
 * Draws the static models supplied by a `StaticModelSource` on the current outdoor map.
 *
 * The mesh and the textures are uploaded to the GPU once per map entry. GPU resources are released when the map
 * changes or when `release` is called.
 */
class OpenGLStaticModels {
 public:
    OpenGLStaticModels();
    ~OpenGLStaticModels();

    OpenGLStaticModels(const OpenGLStaticModels &) = delete;
    OpenGLStaticModels &operator=(const OpenGLStaticModels &) = delete;

    /**
     * @return                          Shader program loaded from `glmodel.vert` and `glmodel.frag`.
     */
    [[nodiscard]] OpenGLShader &shader() {
        return _shader;
    }

    /**
     * Releases all GPU resources owned by this object. The next draw uploads the models again.
     */
    void release();

    /**
     * Draws the models of the current map.
     *
     * @param source                    Model source, or null to draw nothing.
     * @param projection                Projection matrix of the current scene.
     * @param view                      View matrix of the current scene.
     * @param sun                       Directional light matching the outdoor buildings.
     * @param fog                       Fog parameters matching the outdoor buildings.
     * @param gamma                     Gamma value matching the outdoor buildings.
     */
    void draw(StaticModelSource *source, const glm::mat4 &projection, const glm::mat4 &view, const SunLightUniform &sun,
              const FogUniforms &fog, float gamma);

 private:
    struct MaterialTextures {
        GLuint color = 0;
        GLuint normal = 0;
        GLuint roughness = 0;
    };

    struct Batch {
        OpenGLVertexBuffer<StaticModelVertex> buffer;
        int vertexCount = 0;
        int material = 0;
    };

    struct Model {
        Vec3f boundsMin;
        Vec3f boundsMax;
        std::vector<MaterialTextures> materials;
        std::vector<Batch> batches;
    };

    void loadMap(StaticModelSource *source, std::string_view mapFileName);
    void releaseModels();

 private:
    OpenGLShader _shader;
    std::string _loadedMap;
    std::vector<Model> _models;
};

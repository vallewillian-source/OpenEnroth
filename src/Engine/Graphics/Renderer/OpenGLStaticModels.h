#pragma once

#include <string>
#include <string_view>
#include <unordered_map>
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
 * Meshes and textures are uploaded once per unique model file and shared by all of its instances. Each instance is
 * drawn with its own placement transform. GPU resources are released when the map changes or when `release` is called.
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

    struct Mesh {
        std::vector<MaterialTextures> materials;
        std::vector<Batch> batches;
    };

    struct Instance {
        int mesh = 0;
        Vec3f boundsMin;
        Vec3f boundsMax;
        Vec3f position;
        float heading = 90.0f;
        float scale = 100.0f;
    };

    void loadMap(StaticModelSource *source, std::string_view mapFileName);
    void releaseModels();

 private:
    OpenGLShader _shader;
    std::string _loadedMap;
    std::vector<Mesh> _meshes;
    std::unordered_map<std::string, int> _meshByPath;
    std::vector<Instance> _instances;
};

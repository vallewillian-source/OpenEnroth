#include "OpenGLStaticModels.h"

#include <algorithm>
#include <cmath>
#include <exception>
#include <limits>

#include <glm/gtc/matrix_transform.hpp>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Engine/Engine.h"
#include "Engine/Graphics/Camera.h"
#include "Engine/Tables/MapTable.h"
#include "Library/Color/Color.h"
#include "Library/Image/Image.h"
#include "Library/Image/Png.h"
#include "Library/Logger/Logger.h"
#include "Utility/Memory/Blob.h"

#include "OpenGLShaderParams.h"

static GLuint uploadTextureImage(const RgbaImage &image) {
    GLuint texture = 0;
    glGenTextures(1, &texture);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, image.width(), image.height(), 0, GL_RGBA, GL_UNSIGNED_BYTE, image.pixels().data());
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glBindTexture(GL_TEXTURE_2D, 0);
    return texture;
}

static GLuint uploadTexture(const Blob &pngData, std::string_view modelPath, std::string_view materialName,
                            const char *kind, Color fallbackColor) {
    if (!pngData)
        return uploadTextureImage(RgbaImage::solid(fallbackColor, 1, 1));

    try {
        RgbaImage image = png::decode(pngData);
        return uploadTextureImage(image);
    } catch (const std::exception &e) {
        MM_WARNING("Static model '{}' material '{}' has an unreadable {} texture: {}. Using a flat texture.",
                   modelPath, materialName, kind, e.what());
        return uploadTextureImage(RgbaImage::solid(fallbackColor, 1, 1));
    }
}

static Vec3f transformModelPosition(Vec3f position, float heading, float scale, const Vec3f &translation) {
    position = position * scale;
    float angle = (heading - 90.0f) * static_cast<float>(M_PI) / 180.0f;
    float c = std::cos(angle);
    float s = std::sin(angle);
    return Vec3f(position.x * c - position.y * s, position.x * s + position.y * c, position.z) + translation;
}

static glm::mat4 modelMatrix(const Vec3f &position, float heading, float scale) {
    float angle = (heading - 90.0f) * static_cast<float>(M_PI) / 180.0f;
    return glm::translate(glm::mat4(1.0f), glm::vec3(position.x, position.y, position.z)) *
           glm::rotate(glm::mat4(1.0f), angle, glm::vec3(0.0f, 0.0f, 1.0f)) *
           glm::scale(glm::mat4(1.0f), glm::vec3(scale, scale, scale));
}

static bool isModelVisible(const Vec3f &min, const Vec3f &max) {
    for (int planeIndex = 0; planeIndex < FRUSTUM_PLANE_COUNT; planeIndex++) {
        const glm::vec4 &plane = pCamera3D->FrustumPlanes[planeIndex];
        bool anyInside = false;
        for (int corner = 0; corner < 8 && !anyInside; corner++) {
            Vec3f point((corner & 1) ? max.x : min.x, (corner & 2) ? max.y : min.y, (corner & 4) ? max.z : min.z);
            anyInside = point.x * plane.x + point.y * plane.y + point.z * plane.z >= plane.w;
        }
        if (!anyInside)
            return false;
    }

    const glm::vec3 &camera = pCamera3D->vCameraPos;
    float dx = camera.x - std::clamp(camera.x, min.x, max.x);
    float dy = camera.y - std::clamp(camera.y, min.y, max.y);
    float dz = camera.z - std::clamp(camera.z, min.z, max.z);
    float farClip = pCamera3D->GetFarClip();
    if (dx * dx + dy * dy + dz * dz > farClip * farClip)
        return false;

    float farthestX = std::abs(camera.x - min.x) > std::abs(camera.x - max.x) ? min.x : max.x;
    float farthestY = std::abs(camera.y - min.y) > std::abs(camera.y - max.y) ? min.y : max.y;
    float farthestZ = std::abs(camera.z - min.z) > std::abs(camera.z - max.z) ? min.z : max.z;
    dx = camera.x - farthestX;
    dy = camera.y - farthestY;
    dz = camera.z - farthestZ;
    float nearClip = pCamera3D->GetNearClip();
    return dx * dx + dy * dy + dz * dz >= nearClip * nearClip;
}

OpenGLStaticModels::OpenGLStaticModels() = default;

OpenGLStaticModels::~OpenGLStaticModels() {
    release();
}

void OpenGLStaticModels::release() {
    releaseModels();
    _loadedMap.clear();
}

void OpenGLStaticModels::draw(StaticModelSource *source, const glm::mat4 &projection, const glm::mat4 &view,
                              const SunLightUniform &sun, const FogUniforms &fog, float gamma) {
    if (!source || !engine || !pMapTable || !pCamera3D || engine->_currentLoadedMapId == MAP_INVALID)
        return;

    const std::string &mapFileName = pMapTable->pInfos[engine->_currentLoadedMapId].fileName;
    if (mapFileName.empty())
        return;

    if (mapFileName != _loadedMap) {
        releaseModels();
        _loadedMap = mapFileName;
        loadMap(source, mapFileName);
    }

    if (_instances.empty())
        return;

    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_TRUE);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glFrontFace(GL_CCW);
    glDisable(GL_BLEND);

    _shader.use();
    glUniformMatrix4fv(_shader.uniformLocation("projection"), 1, GL_FALSE, &projection[0][0]);
    glUniformMatrix4fv(_shader.uniformLocation("view"), 1, GL_FALSE, &view[0][0]);
    glUniform3f(_shader.uniformLocation("CameraPos"),
                pCamera3D->vCameraPos.x, pCamera3D->vCameraPos.y, pCamera3D->vCameraPos.z);
    glUniform1f(_shader.uniformLocation("gamma"), gamma);
    glUniform3f(_shader.uniformLocation("sun.direction"), sun.direction.x, sun.direction.y, sun.direction.z);
    glUniform3f(_shader.uniformLocation("sun.ambient"), sun.ambient.r, sun.ambient.g, sun.ambient.b);
    glUniform3f(_shader.uniformLocation("sun.diffuse"), sun.diffuse.r, sun.diffuse.g, sun.diffuse.b);
    glUniform3f(_shader.uniformLocation("sun.specular"), sun.specular.r, sun.specular.g, sun.specular.b);
    fog.submit(_shader);
    glUniform1i(_shader.uniformLocation("colorMap"), 0);
    glUniform1i(_shader.uniformLocation("normalMap"), 1);
    glUniform1i(_shader.uniformLocation("roughnessMap"), 2);
    GLint modelLocation = _shader.uniformLocation("model");

    for (const Instance &instance : _instances) {
        if (!isModelVisible(instance.boundsMin, instance.boundsMax))
            continue;

        const Mesh &mesh = _meshes[instance.mesh];
        glm::mat4 transform = modelMatrix(instance.position, instance.heading, instance.scale);
        glUniformMatrix4fv(modelLocation, 1, GL_FALSE, &transform[0][0]);

        for (const Batch &batch : mesh.batches) {
            const MaterialTextures &textures = mesh.materials[batch.material];
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, textures.color);
            glActiveTexture(GL_TEXTURE1);
            glBindTexture(GL_TEXTURE_2D, textures.normal);
            glActiveTexture(GL_TEXTURE2);
            glBindTexture(GL_TEXTURE_2D, textures.roughness);
            batch.buffer.bind();
            glDrawArrays(GL_TRIANGLES, 0, batch.vertexCount);
        }
    }

    OpenGLVertexBuffer<StaticModelVertex>::unbind();
    glActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_2D, 0);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, 0);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, 0);
    _shader.unuse();
}

void OpenGLStaticModels::loadMap(StaticModelSource *source, std::string_view mapFileName) {
    std::vector<StaticModel> models;
    try {
        models = source->modelsForMap(mapFileName);
    } catch (const std::exception &e) {
        MM_WARNING("Failed to load static models for map '{}': {}.", mapFileName, e.what());
        return;
    }

    for (StaticModel &model : models) {
        int meshIndex = -1;
        auto cached = _meshByPath.find(model.path);
        if (cached != _meshByPath.end()) {
            meshIndex = cached->second;
        } else {
            Mesh mesh;
            const int materialCount = static_cast<int>(model.materials.size());
            for (const StaticModelBatch &batch : model.batches) {
                if (batch.vertices.empty() || batch.material < 0 || batch.material >= materialCount)
                    continue;

                Batch gpuBatch;
                gpuBatch.material = batch.material;
                gpuBatch.vertexCount = static_cast<int>(batch.vertices.size());
                gpuBatch.buffer.reset(GL_STATIC_DRAW,
                                      &StaticModelVertex::position, &StaticModelVertex::normal, &StaticModelVertex::texcoord);
                gpuBatch.buffer.update(batch.vertices);
                mesh.batches.push_back(std::move(gpuBatch));
            }
            if (mesh.batches.empty())
                continue;

            for (const StaticModelMaterial &material : model.materials) {
                MaterialTextures textures;
                textures.color = uploadTexture(material.colorPng, model.path, material.name, "color", Color(255, 255, 255));
                textures.normal = uploadTexture(material.normalPng, model.path, material.name, "normal", Color(128, 128, 255));
                textures.roughness = uploadTexture(material.roughnessPng, model.path, material.name, "roughness", Color(128, 128, 128));
                mesh.materials.push_back(textures);
            }

            meshIndex = static_cast<int>(_meshes.size());
            _meshes.push_back(std::move(mesh));
            _meshByPath.emplace(model.path, meshIndex);
        }

        Instance instance;
        instance.mesh = meshIndex;
        instance.position = model.position;
        instance.heading = model.heading;
        instance.scale = model.scale;
        instance.boundsMin = Vec3f(std::numeric_limits<float>::max(), std::numeric_limits<float>::max(), std::numeric_limits<float>::max());
        instance.boundsMax = Vec3f(std::numeric_limits<float>::lowest(), std::numeric_limits<float>::lowest(), std::numeric_limits<float>::lowest());
        for (int corner = 0; corner < 8; corner++) {
            Vec3f local((corner & 1) ? model.boundsMax.x : model.boundsMin.x,
                        (corner & 2) ? model.boundsMax.y : model.boundsMin.y,
                        (corner & 4) ? model.boundsMax.z : model.boundsMin.z);
            Vec3f world = transformModelPosition(local, model.heading, model.scale, model.position);
            instance.boundsMin = Vec3f(std::min(instance.boundsMin.x, world.x), std::min(instance.boundsMin.y, world.y), std::min(instance.boundsMin.z, world.z));
            instance.boundsMax = Vec3f(std::max(instance.boundsMax.x, world.x), std::max(instance.boundsMax.y, world.y), std::max(instance.boundsMax.z, world.z));
        }
        _instances.push_back(instance);
    }
}

void OpenGLStaticModels::releaseModels() {
    for (Mesh &mesh : _meshes) {
        for (MaterialTextures &textures : mesh.materials) {
            if (textures.color)
                glDeleteTextures(1, &textures.color);
            if (textures.normal)
                glDeleteTextures(1, &textures.normal);
            if (textures.roughness)
                glDeleteTextures(1, &textures.roughness);
        }
        mesh.batches.clear();
    }
    _meshes.clear();
    _meshByPath.clear();
    _instances.clear();
}

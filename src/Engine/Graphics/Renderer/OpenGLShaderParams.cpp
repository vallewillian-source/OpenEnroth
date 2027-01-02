#include "OpenGLShaderParams.h"

#include <cassert>
#include <string>

#include <glad/gl.h> // NOLINT: this is not a C system include.

#include "OpenGLShader.h"

void FogUniforms::submit(const OpenGLShader &shader, bool decal) const {
    // Fog color is optimised out in decal shader
    if (!decal)
        glUniform3f(shader.uniformLocation("fog.color"), color.r, color.g, color.b);
    glUniform1f(shader.uniformLocation("fog.weakDensity"), weakDensity);
    glUniform1f(shader.uniformLocation("fog.strongDensity"), strongDensity);
    glUniform1f(shader.uniformLocation("fog.weakDistance"), weakDistance);
    glUniform1f(shader.uniformLocation("fog.strongDistance"), strongDistance);
    glUniform1f(shader.uniformLocation("fog.clipDistance"), clipDistance);
}

void LineUniforms::submit(const OpenGLShader &shader) const {
    glUniformMatrix4fv(shader.uniformLocation("projection"), 1, GL_FALSE, &projection[0][0]);
    glUniformMatrix4fv(shader.uniformLocation("view"), 1, GL_FALSE, &view[0][0]);
}

void ForcePerUniforms::submit(const OpenGLShader &shader) const {
    glUniformMatrix4fv(shader.uniformLocation("projection"), 1, GL_FALSE, &projection[0][0]);
    glUniformMatrix4fv(shader.uniformLocation("view"), 1, GL_FALSE, &view[0][0]);
    glUniform1i(shader.uniformLocation("texture0"), texture0);
    fog.submit(shader);
}

void TwoDUniforms::submit(const OpenGLShader &shader) const {
    glUniformMatrix4fv(shader.uniformLocation("projection"), 1, GL_FALSE, &projection[0][0]);
    glUniformMatrix4fv(shader.uniformLocation("view"), 1, GL_FALSE, &view[0][0]);
    glUniform1i(shader.uniformLocation("paltex2D"), paltex2D);
    glUniform1i(shader.uniformLocation("texture0"), texture0);
}

void TextUniforms::submit(const OpenGLShader &shader) const {
    glUniformMatrix4fv(shader.uniformLocation("projection"), 1, GL_FALSE, &projection[0][0]);
    glUniformMatrix4fv(shader.uniformLocation("view"), 1, GL_FALSE, &view[0][0]);
    glUniform1i(shader.uniformLocation("texture0"), texture0);
}

void DecalUniforms::submit(const OpenGLShader &shader) const {
    glUniformMatrix4fv(shader.uniformLocation("projection"), 1, GL_FALSE, &projection[0][0]);
    glUniformMatrix4fv(shader.uniformLocation("view"), 1, GL_FALSE, &view[0][0]);
    glUniform1f(shader.uniformLocation("decalbias"), decalBias);
    glUniform1i(shader.uniformLocation("texture0"), texture0);
    fog.submit(shader, true);
}

void BillboardUniforms::submit(const OpenGLShader &shader) const {
    glUniformMatrix4fv(shader.uniformLocation("projection"), 1, GL_FALSE, &projection[0][0]);
    glUniformMatrix4fv(shader.uniformLocation("view"), 1, GL_FALSE, &view[0][0]);
    glUniform1f(shader.uniformLocation("gamma"), gamma);
    glUniform1i(shader.uniformLocation("paltex2D"), paltex2D);
    glUniform1i(shader.uniformLocation("texture0"), texture0);
    fog.submit(shader);
}

void VegetationUniforms::submit(const OpenGLShader &shader) const {
    glUniformMatrix4fv(shader.uniformLocation("projection"), 1, GL_FALSE, &projection[0][0]);
    glUniformMatrix4fv(shader.uniformLocation("view"), 1, GL_FALSE, &view[0][0]);
    glUniformMatrix3fv(shader.uniformLocation("cameraRotation"), 1, GL_FALSE, &cameraRotation[0][0]);
    glUniform3f(shader.uniformLocation("cameraPos"), cameraPos.x, cameraPos.y, cameraPos.z);
    glUniform2f(shader.uniformLocation("viewportCenter"), viewportCenter.x, viewportCenter.y);
    glUniform1f(shader.uniformLocation("viewPlaneDist"), viewPlaneDist);
    glUniform1f(shader.uniformLocation("nearClip"), nearClip);
    glUniform1f(shader.uniformLocation("farClip"), farClip);
    glUniform1f(shader.uniformLocation("maxDistance"), maxDistance);
    glUniform1f(shader.uniformLocation("fadeStart"), fadeStart);
    glUniform1f(shader.uniformLocation("gamma"), gamma);
    glUniform1i(shader.uniformLocation("paltex2D"), paltex2D);
    glUniform1i(shader.uniformLocation("texture0"), texture0);
    glUniform1i(shader.uniformLocation("lightData"), lightData);
    glUniform1i(shader.uniformLocation("tintArmageddon"), tintArmageddon);
    glUniform1i(shader.uniformLocation("tintNight"), tintNight);
    glUniform1i(shader.uniformLocation("tintUnderwater"), tintUnderwater);
    glUniform1f(shader.uniformLocation("fogDensity"), fogDensity);
    glUniform1i(shader.uniformLocation("maxTerrainDimming"), maxTerrainDimming);
    glUniform3f(shader.uniformLocation("underwaterColor"), underwaterColor.x, underwaterColor.y, underwaterColor.z);
    glUniform1i(shader.uniformLocation("lightCount"), lightCount);
    fog.submit(shader);
}

static void submitSunLight(const OpenGLShader &shader, const SunLightUniform &sun) {
    glUniform3f(shader.uniformLocation("sun.direction"), sun.direction.x, sun.direction.y, sun.direction.z);
    glUniform3f(shader.uniformLocation("sun.ambient"), sun.ambient.r, sun.ambient.g, sun.ambient.b);
    glUniform3f(shader.uniformLocation("sun.diffuse"), sun.diffuse.r, sun.diffuse.g, sun.diffuse.b);
    glUniform3f(shader.uniformLocation("sun.specular"), sun.specular.r, sun.specular.g, sun.specular.b);
}

static void submitPointLight(const OpenGLShader &shader, const PointLightUniform &light, int index) {
    std::string prefix = "fspointlights[" + std::to_string(index) + "].";
    glUniform1f(shader.uniformLocation((prefix + "type").c_str()), light.type);
    glUniform3f(shader.uniformLocation((prefix + "position").c_str()), light.position.x, light.position.y, light.position.z);
    glUniform3f(shader.uniformLocation((prefix + "ambient").c_str()), light.ambient.r, light.ambient.g, light.ambient.b);
    glUniform3f(shader.uniformLocation((prefix + "diffuse").c_str()), light.diffuse.r, light.diffuse.g, light.diffuse.b);
    glUniform3f(shader.uniformLocation((prefix + "specular").c_str()), light.specular.r, light.specular.g, light.specular.b);
    glUniform1f(shader.uniformLocation((prefix + "radius").c_str()), light.radius);
}

template<size_t N>
static void submitPointLights(const OpenGLShader &shader, const std::array<PointLightUniform, N> &lights, int count) {
    assert(count >= 0 && count <= static_cast<int>(N));
    glUniform1i(shader.uniformLocation("numPointLights"), count);
    for (int i = 0; i < count; ++i)
        submitPointLight(shader, lights[i], i);
}

void TerrainUniforms::submit(const OpenGLShader &shader) const {
    glUniformMatrix4fv(shader.uniformLocation("projection"), 1, GL_FALSE, &projection[0][0]);
    glUniformMatrix4fv(shader.uniformLocation("view"), 1, GL_FALSE, &view[0][0]);
    glUniform3f(shader.uniformLocation("CameraPos"), cameraPos.x, cameraPos.y, cameraPos.z);
    glUniform1f(shader.uniformLocation("gamma"), gamma);
    glUniform1f(shader.uniformLocation("waterTime"), waterTime);
    glUniform1i(shader.uniformLocation("textureArray1"), textureArray1);
    glUniform1i(shader.uniformLocation("textureArray2"), textureArray2);
    glUniform1i(shader.uniformLocation("groundEnabled"), groundEnabled);
    glUniform2f(shader.uniformLocation("groundOrigin"), groundOrigin.x, groundOrigin.y);
    glUniform2f(shader.uniformLocation("groundSize"), groundSize.x, groundSize.y);
    glUniform1f(shader.uniformLocation("groundCell"), groundCell);
    glUniform1fv(shader.uniformLocation("groundTileUnits[0]"), static_cast<GLsizei>(groundTileUnits.size()), groundTileUnits.data());
    glUniform1i(shader.uniformLocation("groundSplat"), groundSplat);
    glUniform1i(shader.uniformLocation("groundGravel"), groundGravel);
    glUniform1i(shader.uniformLocation("groundAlbedo"), groundAlbedo);
    glUniform1i(shader.uniformLocation("groundNormal"), groundNormal);
    fog.submit(shader);
    submitSunLight(shader, sun);
    submitPointLights(shader, pointLights, numPointLights);
}

void GroundDecalUniforms::submit(const OpenGLShader &shader) const {
    glUniformMatrix4fv(shader.uniformLocation("projection"), 1, GL_FALSE, &projection[0][0]);
    glUniformMatrix4fv(shader.uniformLocation("view"), 1, GL_FALSE, &view[0][0]);
    glUniform3f(shader.uniformLocation("CameraPos"), cameraPos.x, cameraPos.y, cameraPos.z);
    glUniform1f(shader.uniformLocation("gamma"), gamma);
    glUniform1i(shader.uniformLocation("decalArray"), decalArray);
    fog.submit(shader);
    submitSunLight(shader, sun);
    submitPointLights(shader, pointLights, numPointLights);
}

void CanopyUniforms::submit(const OpenGLShader &shader) const {
    glUniformMatrix4fv(shader.uniformLocation("projection"), 1, GL_FALSE, &projection[0][0]);
    glUniformMatrix4fv(shader.uniformLocation("view"), 1, GL_FALSE, &view[0][0]);
    glUniform3f(shader.uniformLocation("CameraPos"), cameraPos.x, cameraPos.y, cameraPos.z);
    glUniform1f(shader.uniformLocation("gamma"), gamma);
    glUniform1f(shader.uniformLocation("fadeStart"), fadeStart);
    glUniform1f(shader.uniformLocation("fadeEnd"), fadeEnd);
    glUniform1i(shader.uniformLocation("canopyTexture"), texture0);
    fog.submit(shader);
    submitSunLight(shader, sun);
}

void OutBuildUniforms::submit(const OpenGLShader &shader) const {
    glUniformMatrix4fv(shader.uniformLocation("projection"), 1, GL_FALSE, &projection[0][0]);
    glUniformMatrix4fv(shader.uniformLocation("view"), 1, GL_FALSE, &view[0][0]);
    glUniform3f(shader.uniformLocation("CameraPos"), cameraPos.x, cameraPos.y, cameraPos.z);
    glUniform1f(shader.uniformLocation("gamma"), gamma);
    glUniform1i(shader.uniformLocation("waterframe"), waterframe);
    glUniform1i(shader.uniformLocation("flowtimer"), flowtimer);
    glUniform1i(shader.uniformLocation("flowtimerms"), flowtimerms);
    glUniform1i(shader.uniformLocation("textureArray0"), textureArray0);
    glUniform1i(shader.uniformLocation("watertiles"), watertiles);
    fog.submit(shader);
    submitSunLight(shader, sun);
    submitPointLights(shader, pointLights, numPointLights);
}

void BSPUniforms::submit(const OpenGLShader &shader) const {
    glUniformMatrix4fv(shader.uniformLocation("projection"), 1, GL_FALSE, &projection[0][0]);
    glUniformMatrix4fv(shader.uniformLocation("view"), 1, GL_FALSE, &view[0][0]);
    glUniform3f(shader.uniformLocation("CameraPos"), cameraPos.x, cameraPos.y, cameraPos.z);
    glUniform1f(shader.uniformLocation("gamma"), gamma);
    glUniform1i(shader.uniformLocation("waterframe"), waterframe);
    glUniform1i(shader.uniformLocation("flowtimer"), flowtimer);
    glUniform1i(shader.uniformLocation("flowtimerms"), flowtimerms);
    glUniform1i(shader.uniformLocation("textureArray0"), textureArray0);
    submitSunLight(shader, sun);
    submitPointLights(shader, pointLights, numPointLights);
}

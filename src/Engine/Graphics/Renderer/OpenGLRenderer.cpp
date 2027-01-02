#include "OpenGLRenderer.h"

#include "OpenGLVertexBuffer.h"

#include <cassert>
#include <cmath>
#include <algorithm>
#include <array>
#include <cstddef>
#include <iterator>
#include <limits>
#include <memory>
#include <utility>
#include <map>
#include <string>
#include <tuple>
#include <vector>

#include <glad/gl.h> // NOLINT: not a C system header.

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <imgui/backends/imgui_impl_opengl3.h> // NOLINT: not a C system header.

#include "Engine/Engine.h"
#include "Engine/Resources/EngineFileSystem.h"
#include "Engine/EngineGlobals.h"
#include "Engine/Graphics/BspRenderer.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Lighting.h"
#include "Engine/Graphics/DecalBuilder.h"
#include "Engine/Objects/Decoration.h"
#include "Engine/Graphics/LightsStack.h"
#include "Engine/Graphics/Outdoor.h"
#include "Engine/ModHooks/GroundDetailSource.h"
#include "Engine/Tables/MapTable.h"
#include "Engine/Graphics/Indoor.h"
#include "Engine/Graphics/ParticleEngine.h"
#include "Engine/Tables/TextureFrameTable.h"
#include "Engine/Graphics/Viewport.h"
#include "Engine/Graphics/Vis.h"
#include "Engine/Graphics/Weather.h"
#include "Engine/Tables/TileTable.h"
#include "Engine/Party.h"
#include "Engine/Resources/ResourceManager.h"
#include "Engine/SpellFxRenderer.h"
#include "Engine/AssetsManager.h"
#include "Engine/EngineCallObserver.h"

#include "Library/FileSystem/Sub/SubFileSystem.h"
#include "Library/Platform/Application/PlatformApplication.h"
#include "Library/Serialization/EnumSerialization.h"
#include "Library/Color/Colorf.h"
#include "Library/Logger/Logger.h"
#include "Library/Geometry/Size.h"
#include "Library/Geometry/Vec.h"
#include "Library/Image/ImageFunctions.h"
#include "Library/Image/Png.h"

#include "Utility/Exception.h"
#include "Utility/String/Format.h"

#include "OpenGLShader.h"

#ifndef LOWORD
    #define LOWORD(l) ((unsigned short)(((std::uintptr_t)(l)) & 0xFFFF))
#endif

static constexpr GLint PALETTE_TEXTURE_UNIT = 1;
static constexpr GLint VEGETATION_LIGHT_TEXTURE_UNIT = 2;
static constexpr int PALETTE_COUNT = 1000; // pal000 to pal999 in bitmaps.lod.
static constexpr int VEGETATION_LIGHT_TEXTURE_WIDTH = 256;
static constexpr int VEGETATION_LIGHT_TEXTURE_HEIGHT = 4;
static constexpr int VEGETATION_MAX_LIGHTS = 800;

static constexpr int DEFAULT_AMBIENT_LIGHT_LEVEL = 0;

// globals
//TODO(pskelton): Combine and contain
std::array<RenderBillboard, 500> pBillboardRenderList;
int uNumBillboardsToDraw;
static RenderVertexSoft array_73D150[20];
static RenderVertexSoft VertexRenderList[50];

static GLuint framebuffer = 0;
static GLuint framebufferTextures[2] = {0, 0};
static GLuint sceneFramebuffer = 0;
static GLuint sceneFramebufferTextures[2] = {0, 0};
static Sizei sceneFramebufferSize = {0, 0};
static GLuint panelsFramebuffer = 0;
static GLuint panelsTexture = 0;
static bool OpenGLES = false;

/**
 * Normal-weather outdoor haze: the neutral time-of-day tint pushed toward light sky blue.
 *
 * @param neutral                   Neutral tint from GetActorTintColor.
 * @return                          Haze color tinted toward light sky blue.
 */
static Colorf outdoorAirFogTint(Colorf neutral) {
    return Colorf(neutral.r * 0.80f, neutral.g * 0.91f, neutral.b, neutral.a);
}

static SunLightUniform outdoorSunUniforms() {
    float ambient = pParty->uCurrentMinute + pParty->uCurrentHour * 60.0f; // 0 - > 1439
    ambient = 0.15 + (sinf(((ambient - 360.0f) * 2 * M_PI) / 1440) + 1) * 0.27f;
    float diffuseon = pWeather->bNight ? 0.0f : 1.0f;

    SunLightUniform sun;
    sun.direction = pOutdoor->vSunlight;
    sun.ambient = Colorf(ambient, ambient, ambient);
    sun.diffuse = Colorf(diffuseon * (ambient + 0.3f), diffuseon * (ambient + 0.3f), diffuseon * (ambient + 0.3f));
    sun.specular = Colorf(diffuseon * 0.35f * ambient, diffuseon * 0.28f * ambient, 0.0f);

    if (pParty->armageddon_timer) {
        sun.ambient = Colorf(1.0f, 0.0f, 0.0f);
        sun.diffuse = Colorf(1.0f, 0.0f, 0.0f);
        sun.specular = Colorf(0.0f, 0.0f, 0.0f);
    }
    return sun;
}


namespace detail_gl_error {
MM_DEFINE_ENUM_SERIALIZATION_FUNCTIONS(GLenum, CASE_SENSITIVE, {
    { GL_INVALID_OPERATION, "INVALID_OPERATION" },
    { GL_INVALID_ENUM, "INVALID_ENUM" },
    { GL_INVALID_VALUE, "INVALID_VALUE" },
    { GL_OUT_OF_MEMORY, "OUT_OF_MEMORY" },
    { GL_INVALID_FRAMEBUFFER_OPERATION, "INVALID_FRAMEBUFFER_OPERATION" }
})
} // namespace detail_gl_error

// improved error check - using glad post call back
void GL_Check_Errors(void *ret, const char *name, GLADapiproc apiproc, int len_args, ...) {
    GLenum err = glad_glGetError();

    while (err != GL_NO_ERROR) {
        std::string error;
        if (!detail_gl_error::trySerialize(err, &error))
            error = "Unknown Error";

        MM_WARNING("OpenGL error ({}): {} from function {}", err, error, name);

        err = glad_glGetError();
    }
}

namespace detail_fb_error {
MM_DEFINE_ENUM_SERIALIZATION_FUNCTIONS(GLenum, CASE_SENSITIVE, {
    {GL_FRAMEBUFFER_UNDEFINED, "framebuffer is undefined"},
    {GL_FRAMEBUFFER_INCOMPLETE_ATTACHMENT, "framebuffer has missing attachment"},
    {GL_FRAMEBUFFER_INCOMPLETE_MISSING_ATTACHMENT, "framebuffer has incomplete attachment"},
    {GL_FRAMEBUFFER_UNSUPPORTED, "framebuffer is unsupported"},
    {GL_FRAMEBUFFER_INCOMPLETE_MULTISAMPLE, "framebuffer has incomplete multisample"},
    {0, "unknown error"}
})
} // namespace detail_fb_error

void GL_Check_Framebuffer(const char *name) {
    std::string error;

    GLenum status = glCheckFramebufferStatus(GL_DRAW_FRAMEBUFFER);
    if (!detail_fb_error::trySerialize(status, &error))
        return;

    MM_WARNING("OpenGL Framebuffer error ({}): {} from function {}", status, error, name);
}

// sky billboard stuff

void SkyBillboardStruct::CalcSkyFrustumVec(int x1, int y1, int z1, int x2, int y2, int z2) {
    // 6 0 0 0 6 0

    // TODO(pskelton): clean up and move out of here

    float cosz = pCamera3D->_yawRotationCosine;
    float cosx = pCamera3D->_pitchRotationCosine;
    float sinz = pCamera3D->_yawRotationSine;
    float sinx = pCamera3D->_pitchRotationSine;

    // positions all minus ?
    float v11 = cosz * -pCamera3D->vCameraPos.x + sinz * -pCamera3D->vCameraPos.y;
    float v24 = cosz * -pCamera3D->vCameraPos.y - sinz * -pCamera3D->vCameraPos.x;

    // cam position transform
    if (pCamera3D->_viewPitch) {
        this->field_0_party_dir_x = (v11 * cosx) + (-pCamera3D->vCameraPos.z * sinx);
        this->field_4_party_dir_y = v24;
        this->field_8_party_dir_z = (-pCamera3D->vCameraPos.z * cosx) /*-*/ + (v11 * sinx);
    } else {
        this->field_0_party_dir_x = v11;
        this->field_4_party_dir_y = v24;
        this->field_8_party_dir_z = (-pCamera3D->vCameraPos.z);
    }

    // set 1 position transfrom (6 0 0) looks like cam left vector
    if (pCamera3D->_viewPitch) {
        float v17 = (x1 * cosz) + (y1 * sinz);

        this->CamVecLeft_Y = (v17 * cosx) + (z1 * sinx); // dz
        this->CamVecLeft_X = (y1 * cosz) - (x1 * sinz); // dx
        this->CamVecLeft_Z = (z1 * cosx) /*-*/ + (v17 * sinx); // dy
    } else {
        this->CamVecLeft_Y = (x1 * cosz) + (y1 * sinz); // dz
        this->CamVecLeft_X = (y1 * cosz) - (x1 * sinz); // dx
        this->CamVecLeft_Z = static_cast<float>(z1); // dy
    }

    // set 2 position transfrom (0 1 0) looks like cam front vector
    if (pCamera3D->_viewPitch) {
        float v19 = (x2 * cosz) + (y2 * sinz);

        this->CamVecFront_Y = (v19 * cosx) + (z2 * sinx); // dz
        this->CamVecFront_X = (y2 * cosz) - (x2 * sinz); // dx
        this->CamVecFront_Z = (z2 * cosx) /*-*/ + (v19 * sinx); // dy
    } else {
        this->CamVecFront_Y = (x2 * cosz) + (y2 * sinz); // dz
        this->CamVecFront_X = (y2 * cosz) - (x2 * sinz); // dx
        this->CamVecFront_Z = static_cast<float>(z2); // dy
    }

    this->CamLeftDot =
        (this->CamVecLeft_X * this->field_0_party_dir_x) +
        (this->CamVecLeft_Y * this->field_4_party_dir_y) +
        (this->CamVecLeft_Z * this->field_8_party_dir_z);
    this->CamFrontDot =
        (this->CamVecFront_X * this->field_0_party_dir_x) +
        (this->CamVecFront_Y * this->field_4_party_dir_y) +
        (this->CamVecFront_Z * this->field_8_party_dir_z);
}

static int waterAnimationFrame() {
    // Water animation in vanilla was borked, or so it seems. Water has 7 frames, frame durations are:
    //
    // Frame    0       1       2       3       4       5       6       Total
    // Vanilla  1/12s   1/6s    1/6s    1/6s    1/6s    1/6s    1/12s   1s
    // OE       1/7s    1/7s    1/7s    1/7s    1/7s    1/7s    1/7s    1s
    return static_cast<int>(std::floor(std::fmod(animTimer->time().realtimeSecondsFloat(), 1.0f) * 7.0f));
}

OpenGLRenderer::OpenGLRenderer(
    std::shared_ptr<GameConfig> config,
    DecalBuilder *decal_builder,
    SpellFxRenderer *spellfx
) : BaseRenderer(config, decal_builder, spellfx) {}

OpenGLRenderer::~OpenGLRenderer() {
    MM_INFO("RenderGl - Destructor");
    releaseVegetationRegions();
    releaseSolidFillTexture();
}

RgbaImage OpenGLRenderer::ReadScreenPixels() {
    RgbaImage result = RgbaImage::uninitialized(outputRender.w, outputRender.h);
    int readX = 0;
    int readY = 0;
    if (frameLayout.fullscreenHud) {
        readX = -frameLayout.logicalRect.x;
        readY = -frameLayout.logicalRect.y;
    }
    if (outputRender != outputPresent || frameLayout.isLayered())
        glBindFramebuffer(GL_READ_FRAMEBUFFER, framebuffer);
    glReadPixels(readX, readY, outputRender.w, outputRender.h, GL_RGBA, GL_UNSIGNED_BYTE, result.pixels().data());
    if (outputRender != outputPresent || frameLayout.isLayered())
        glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
    return result;
}

void OpenGLRenderer::ClearTarget() {
    /* TODO(Gerark) Should we bind to the framebuffer before clearing?
    if (outputRender != outputPresent) {
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, framebuffer);
    }
    */

    glClearColor(0, 0, 0, 0/*0.9f, 0.5f, 0.1f, 1.0f*/);
    glClearDepthf(1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    return;
}

void OpenGLRenderer::BeginLines2D() {
    if (!_lineVertices.empty())
        MM_TRACE("BeginLines with points still stored in buffer");

    DrawTwodVerts();

    if (!_lineBuffer)
        _lineBuffer.reset(GL_DYNAMIC_DRAW, &LineVertex::pos, &LineVertex::color);
}

void OpenGLRenderer::EndLines2D() {
    if (_lineVertices.empty()) return;

    _lineBuffer.update(_lineVertices);
    _lineBuffer.bind();

    lineshader.use();

    LineUniforms uniforms;
    uniforms.projection = projmat;
    uniforms.view = viewmat;
    uniforms.submit(lineshader);

    glDrawArrays(GL_LINES, 0, _lineVertices.size());
    drawcalls++;

    lineshader.unuse();
    _lineBuffer.unbind();

    _lineVertices.clear();
}

void OpenGLRenderer::RasterLine2D(Pointi a, Pointi b, Color acolor, Color bcolor) {
    LineVertex &v1 = _lineVertices.emplace_back();
    v1.pos = a.toFloat();
    v1.color = acolor.toColorf();

    LineVertex &v2 = _lineVertices.emplace_back();
    v2.pos = b.toFloat();
    v2.color = bcolor.toColorf();
}

void OpenGLRenderer::BeginScene3D() {
    BaseRenderer::BeginScene3D();
    _sceneBegunThisFrame = true;
    _pausedWorld = false;

    // Setup for 3D

    if (frameLayout.isLayered()) {
        if (!frameLayout.fullscreenHud) {
            glBindFramebuffer(GL_DRAW_FRAMEBUFFER, framebuffer);
            glFramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, framebufferTextures[0], 0);
            glFramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, framebufferTextures[1], 0);
            GL_Check_Framebuffer(__FUNCTION__);

            glDisable(GL_SCISSOR_TEST);
            glClearColor(0, 0, 0, 0);
            glClear(GL_COLOR_BUFFER_BIT);
        }

        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, sceneFramebuffer);
        GL_Check_Framebuffer(__FUNCTION__);

        _sceneTargetActive = true;
        glEnable(GL_SCISSOR_TEST);
        SetUIClipRect(frameLayout.fullscreenHud ? frameLayout.logicalRect : clipRect);
    } else if (outputRender != outputPresent) {
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, framebuffer);
        glFramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, framebufferTextures[0], 0);
        glFramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, framebufferTextures[1], 0);

        GL_Check_Framebuffer(__FUNCTION__);
        _sceneTargetActive = false;
    } else {
        _sceneTargetActive = false;
    }

    glDepthMask(GL_TRUE);
    glEnable(GL_DEPTH_TEST);

    glClearColor(0, 0, 0, 0/*0.9f, 0.5f, 0.1f, 1.0f*/);
    glClearDepthf(1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    SetFogParametersGL();
    gamma = 0.6f + 0.1f * config->graphics.Gamma.value();
}

void OpenGLRenderer::BeginPausedScene3D() {
    if (!frameLayout.fullscreenHud) {
        BeginScene3D();
        return;
    }

    BaseRenderer::BeginScene3D();
    _sceneBegunThisFrame = true;
    _pausedWorld = true;

    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, sceneFramebuffer);
    GL_Check_Framebuffer(__FUNCTION__);

    _sceneTargetActive = true;
    glEnable(GL_SCISSOR_TEST);
    SetUIClipRect(frameLayout.logicalRect);

    glDepthMask(GL_TRUE);
    glEnable(GL_DEPTH_TEST);

    SetFogParametersGL();
    gamma = 0.6f + 0.1f * config->graphics.Gamma.value();
}

void OpenGLRenderer::BeginWorldOverlay() {
    if (!frameLayout.fullscreenHud)
        return;

    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, sceneFramebuffer);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDepthMask(GL_FALSE);

    _sceneTargetActive = true;
    SetUIClipRect(frameLayout.logicalRect);
    _set_ortho_projection(true);
    _set_ortho_modelview();
}

void OpenGLRenderer::EndWorldOverlay() {
    if (!frameLayout.fullscreenHud)
        return;

    DrawTwodVerts();
}

void OpenGLRenderer::ClearHudLayers() {
    if (!frameLayout.fullscreenHud)
        return;

    GLint previousFramebuffer = 0;
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &previousFramebuffer);
    bool scissorEnabled = glIsEnabled(GL_SCISSOR_TEST) != GL_FALSE;

    glDisable(GL_SCISSOR_TEST);
    glClearColor(0.0f, 0.0f, 0.0f, 0.0f);

    if (panelsFramebuffer && _panelsLayerUsed) {
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, panelsFramebuffer);
        glClear(GL_COLOR_BUFFER_BIT);
        _panelsLayerUsed = false;
    }
    if (framebuffer) {
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, framebuffer);
        glFramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, framebufferTextures[0], 0);
        glFramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, framebufferTextures[1], 0);
        GL_Check_Framebuffer(__FUNCTION__);
        glClear(GL_COLOR_BUFFER_BIT);
    }

    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, previousFramebuffer);
    if (scissorEnabled)
        glEnable(GL_SCISSOR_TEST);
}

void OpenGLRenderer::BeginPanelLayer() {
    _panelLayerActive = false;
    if (!frameLayout.fullscreenHud || !panelsFramebuffer)
        return;

    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, panelsFramebuffer);
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDepthMask(GL_FALSE);
    glEnable(GL_BLEND);
    glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    glViewport(0, 0, outputPresent.w, outputPresent.h);

    _panelsLayerUsed = true;
    _panelLayerActive = true;
}

void OpenGLRenderer::EndPanelLayer() {
    if (!_panelLayerActive)
        return;
    _panelLayerActive = false;

    if (frameLayout.isLayered()) {
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, framebuffer);
        glFramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, framebufferTextures[0], 0);
        glFramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, framebufferTextures[1], 0);
        GL_Check_Framebuffer(__FUNCTION__);
    } else {
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
    }

    _sceneTargetActive = false;
    if (frameLayout.isLayered())
        SetUIClipRect(clipRect);
    glDepthMask(GL_FALSE);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_SCISSOR_TEST);
    _set_ortho_projection();
    _set_ortho_modelview();
}

void OpenGLRenderer::DrawPanelImage(const RgbaImage &image, const Recti &srcRect, const Recti &dstRect, Color tint) {
    if (!_panelLayerActive || image.width() <= 0 || image.height() <= 0 || srcRect.isEmpty() || dstRect.isEmpty())
        return;

    GLuint texture = panelTexture(image);
    drawPanelQuad(texture, image.size(), srcRect, dstRect, tint);
}

void OpenGLRenderer::FillPanelRect(const Recti &rect, Color color) {
    if (!_panelLayerActive || rect.isEmpty())
        return;

    GLuint texture = solidFillTexture()->renderId().value();
    drawPanelQuad(texture, Sizei(1, 1), Recti(0, 0, 1, 1), rect, color);
}

GLuint OpenGLRenderer::panelTexture(const RgbaImage &image) {
    auto position = _panelTextures.find(&image);
    if (position != _panelTextures.end())
        return position->second;

    GLuint texture = 0;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, image.width(), image.height(), 0, GL_RGBA, GL_UNSIGNED_BYTE, image.pixels().data());
    glBindTexture(GL_TEXTURE_2D, 0);
    _panelTextures.emplace(&image, texture);
    return texture;
}

void OpenGLRenderer::drawPanelQuad(GLuint texture, Sizei textureSize, const Recti &srcRect, const Recti &dstRect, Color tint) {
    if (!_twodBuffer) {
        _twodBuffer.reset(GL_DYNAMIC_DRAW,
            &TwoDVertex::pos,
            &TwoDVertex::texuv,
            &TwoDVertex::color,
            &TwoDVertex::texid,
            &TwoDVertex::paletteid);
    }

    ensurePaletteTexture();

    const float u1 = static_cast<float>(srcRect.x) / textureSize.w;
    const float v1 = static_cast<float>(srcRect.y) / textureSize.h;
    const float u2 = static_cast<float>(srcRect.x + srcRect.w) / textureSize.w;
    const float v2 = static_cast<float>(srcRect.y + srcRect.h) / textureSize.h;
    const float x1 = static_cast<float>(dstRect.x);
    const float y1 = static_cast<float>(dstRect.y);
    const float x2 = static_cast<float>(dstRect.x + dstRect.w);
    const float y2 = static_cast<float>(dstRect.y + dstRect.h);
    Colorf cf = tint.toColorf();
    float textureId = static_cast<float>(texture);

    std::array<TwoDVertex, 6> vertices = {};
    auto addVertex = [&](int index, float x, float y, float u, float v) {
        TwoDVertex &vertex = vertices[index];
        vertex.pos = Vec3f(x, y, 0.0f);
        vertex.texuv = Vec2f(u, v);
        vertex.color = cf;
        vertex.texid = textureId;
        vertex.paletteid = 0;
    };
    addVertex(0, x1, y1, u1, v1);
    addVertex(1, x2, y1, u2, v1);
    addVertex(2, x2, y2, u2, v2);
    addVertex(3, x1, y1, u1, v1);
    addVertex(4, x2, y2, u2, v2);
    addVertex(5, x1, y2, u1, v2);

    glViewport(0, 0, outputPresent.w, outputPresent.h);

    _twodBuffer.update(vertices);
    _twodBuffer.bind();

    twodshader.use();
    glActiveTexture(GL_TEXTURE0 + PALETTE_TEXTURE_UNIT);
    glBindTexture(GL_TEXTURE_2D, paltex2D);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    TwoDUniforms uniforms;
    uniforms.projection = glm::ortho(0.0f, static_cast<float>(outputPresent.w),
                                     static_cast<float>(outputPresent.h), 0.0f, -1.0f, 1.0f);
    uniforms.view = glm::mat4(1);
    uniforms.paltex2D = PALETTE_TEXTURE_UNIT;
    uniforms.texture0 = 0;
    uniforms.submit(twodshader);

    glDrawArrays(GL_TRIANGLES, 0, vertices.size());
    drawcalls++;

    twodshader.unuse();
    _twodBuffer.unbind();
    glBindTexture(GL_TEXTURE_2D, 0);
}

void OpenGLRenderer::DrawProjectile(float srcX, float srcY, float srcworldview, float srcfovoworldview,
                                    float dstX, float dstY, float dstworldview, float dstfovoworldview,
                                    Ptr<GraphicsImage> texture) {
    // billboards projectile - lightning bolt

    int xDifference = static_cast<int>(std::round(dstX - srcX));
    int yDifference = static_cast<int>(std::round(dstY - srcY));
    int distapprox = Vec2i(xDifference, yDifference).length();

    float v16 = 1.0f / (float)distapprox;
    float srcxmod = (float)yDifference * v16 * srcfovoworldview;
    float srcymod = (float)xDifference * v16 * srcfovoworldview;

    float v20 = srcworldview * 4000.0f / pCamera3D->GetNearClip() / pCamera3D->GetFarClip();
    float v25 = dstworldview * 4000.0f / pCamera3D->GetNearClip() / pCamera3D->GetFarClip();
    float srcrhw = 1.0f / srcworldview;
    float dstxmod = (float)yDifference * v16 * dstfovoworldview;
    float dstymod = (float)xDifference * v16 * dstfovoworldview;
    float srcz = 1.0f - 1.0f / v20;
    float dstz = 1.0f - 1.0f / v25;
    float dstrhw = 1.0f / dstworldview;


    RenderVertexD3D3 v29[4];
    v29[0].pos.x = srcX + srcxmod;
    v29[0].pos.y = srcY - srcymod;
    v29[0].pos.z = srcz;
    v29[0].rhw = srcrhw;
    v29[0].diffuse = colorTable.White;
    v29[0].texcoord.x = 1.0;
    v29[0].texcoord.y = 0.0;

    v29[1].pos.x = dstxmod + dstX;
    v29[1].pos.y = dstY - dstymod;
    v29[1].pos.z = dstz;
    v29[1].rhw = dstrhw;
    v29[1].diffuse = colorTable.White;
    v29[1].texcoord.x = 1.0;
    v29[1].texcoord.y = 1.0;

    v29[2].pos.x = dstX - dstxmod;
    v29[2].pos.y = dstymod + dstY;
    v29[2].pos.z = dstz;
    v29[2].rhw = dstrhw;
    v29[2].diffuse = colorTable.White;
    v29[2].texcoord.x = 0.0;
    v29[2].texcoord.y = 1.0;

    v29[3].pos.x = srcX - srcxmod;
    v29[3].pos.y = srcymod + srcY;
    v29[3].pos.z = srcz;
    v29[3].rhw = srcrhw;
    v29[3].diffuse = colorTable.White;
    v29[3].texcoord.x = 0.0;
    v29[3].texcoord.y = 0.0;

    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE);

    // ErrD3D(pRenderD3D->pDevice->SetRenderState(D3DRENDERSTATE_DITHERENABLE, FALSE));
    glDepthMask(GL_FALSE);
    glDisable(GL_CULL_FACE);

    int texid = 0;

    if (texture)
        texid = texture->renderId().value();

    // load up poly
    for (int z = 0; z < 2; z++) {
        // 123, 134, 145, 156..
        // copy first
        ForcePerVertex &v0 = _forcePerVertices.emplace_back();
        v0.pos = v29[0].pos;
        v0.w = 1.0f;
        v0.texuv = v29[0].texcoord;
        v0.texw = v29[0].rhw;
        v0.screenspace = srcworldview;
        v0.color = colorTable.White.toColorf();
        v0.texid = texid;

        // copy other two (z+1)(z+2)
        for (unsigned i = 1; i < 3; ++i) {
            ForcePerVertex &v = _forcePerVertices.emplace_back();
            v.pos = v29[z + i].pos;
            v.w = 1.0f;
            v.texuv = v29[z + i].texcoord;
            v.texw = v29[z + i].rhw;
            v.screenspace = (z + i == 3) ? srcworldview: dstworldview;
            v.color = colorTable.White.toColorf();
            v.texid = texid;
        }
    }

    // TODO(pskelton): do these need batching?
    DrawForcePerVerts();

    glDisable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ZERO);

    //ErrD3D(pRenderD3D->pDevice->SetRenderState(D3DRENDERSTATE_DITHERENABLE, TRUE));
    glDepthMask(GL_TRUE);
    glEnable(GL_CULL_FACE);
}

void OpenGLRenderer::ScreenFade(Color color, float t) {
    Colorf cf = color.toColorf();
    cf.a = std::clamp(t, 0.0f, 1.0f);

    float drawx = static_cast<float>(pViewport.x);
    float drawy = static_cast<float>(pViewport.y);
    float drawz = static_cast<float>(pViewport.x + pViewport.w - 1);
    float draww = static_cast<float>(pViewport.y + pViewport.h - 1);

    float gltexid = static_cast<float>(solidFillTexture()->renderId().value());

    // 0 1 2 / 0 2 3

    TwoDVertex &v0 = _twodVertices.emplace_back();
    v0.pos = Vec3f(drawx, drawy, 0);
    v0.texuv = Vec2f(0.5f, 0.5f);
    v0.color = cf;
    v0.texid = gltexid;
    v0.paletteid = 0;

    TwoDVertex &v1 = _twodVertices.emplace_back();
    v1.pos = Vec3f(drawz, drawy, 0);
    v1.texuv = Vec2f(0.5f, 0.5f);
    v1.color = cf;
    v1.texid = gltexid;
    v1.paletteid = 0;

    TwoDVertex &v2 = _twodVertices.emplace_back();
    v2.pos = Vec3f(drawz, draww, 0);
    v2.texuv = Vec2f(0.5f, 0.5f);
    v2.color = cf;
    v2.texid = gltexid;
    v2.paletteid = 0;

    ////////////////////////////////

    TwoDVertex &v3 = _twodVertices.emplace_back();
    v3.pos = Vec3f(drawx, drawy, 0);
    v3.texuv = Vec2f(0.5f, 0.5f);
    v3.color = cf;
    v3.texid = 0;
    v3.paletteid = 0;

    TwoDVertex &v4 = _twodVertices.emplace_back();
    v4.pos = Vec3f(drawz, draww, 0);
    v4.texuv = Vec2f(0.5f, 0.5f);
    v4.color = cf;
    v4.texid = gltexid;
    v4.paletteid = 0;

    TwoDVertex &v5 = _twodVertices.emplace_back();
    v5.pos = Vec3f(drawx, draww, 0);
    v5.texuv = Vec2f(0.5f, 0.5f);
    v5.color = cf;
    v5.texid = gltexid;
    v5.paletteid = 0;

    return;
}


void OpenGLRenderer::DrawImage(Ptr<GraphicsImage> img, const Recti &rect, int paletteid, Color uColor32) {
    if (!img) {
        MM_TRACE("Null img passed to DrawImage");
        return;
    }

    Colorf cf = uColor32.toColorf();

    int width = img->width();
    int height = img->height();

    int x = rect.x;
    int y = rect.y;
    int z = rect.x + rect.w;
    int w = rect.y + rect.h;

    // check bounds
    if (!frameLayout.fullscreenHud && (x >= outputRender.w || y >= outputRender.h))
        return;

    // check for overlap
    Recti clippedRect = rect & this->clipRect;
    if (clippedRect.isEmpty())
        return;

    float gltexid = static_cast<float>(img->renderId().value());

    float drawx = clippedRect.x;
    float drawy = clippedRect.y;
    float drawz = clippedRect.x + clippedRect.w;
    float draww = clippedRect.y + clippedRect.h;

    float texx = (drawx - x) / float(z - x);
    float texy = (drawy - y) / float(w - y);
    float texz = (drawz - x) / float(z - x);
    float texw = (draww - y) / float(w - y);

    // 0 1 2 / 0 2 3

    TwoDVertex &v0 = _twodVertices.emplace_back();
    v0.pos = Vec3f(drawx, drawy, 0);
    v0.texuv = Vec2f(texx, texy);
    v0.color = cf;
    v0.texid = gltexid;
    v0.paletteid = paletteid;

    TwoDVertex &v1 = _twodVertices.emplace_back();
    v1.pos = Vec3f(drawz, drawy, 0);
    v1.texuv = Vec2f(texz, texy);
    v1.color = cf;
    v1.texid = gltexid;
    v1.paletteid = paletteid;

    TwoDVertex &v2 = _twodVertices.emplace_back();
    v2.pos = Vec3f(drawz, draww, 0);
    v2.texuv = Vec2f(texz, texw);
    v2.color = cf;
    v2.texid = gltexid;
    v2.paletteid = paletteid;

    ////////////////////////////////

    TwoDVertex &v3 = _twodVertices.emplace_back();
    v3.pos = Vec3f(drawx, drawy, 0);
    v3.texuv = Vec2f(texx, texy);
    v3.color = cf;
    v3.texid = gltexid;
    v3.paletteid = paletteid;

    TwoDVertex &v4 = _twodVertices.emplace_back();
    v4.pos = Vec3f(drawz, draww, 0);
    v4.texuv = Vec2f(texz, texw);
    v4.color = cf;
    v4.texid = gltexid;
    v4.paletteid = paletteid;

    TwoDVertex &v5 = _twodVertices.emplace_back();
    v5.pos = Vec3f(drawx, draww, 0);
    v5.texuv = Vec2f(texx, texw);
    v5.color = cf;
    v5.texid = gltexid;
    v5.paletteid = paletteid;

    return;
}

// TODO(pskelton): sort this - forcing the draw is slow
// TODO(pskelton): stencil masking with opacity would be a better way to do this
void OpenGLRenderer::BlendTextures(int x, int y, Ptr<GraphicsImage> imgin, Ptr<GraphicsImage> imgblend, int time, int start_opacity,
                                   int end_opacity) {
    // thrown together as a crude estimate of the enchaintg effects
    // leaves gap where it shouldnt on dark pixels currently
    // doesnt use opacity params

    if (imgin && imgblend) { // 2 images to blend
        const RgbaImage &itemImage = imgin->rgba();
        const RgbaImage &maskImage = imgblend->rgba();

        RgbaImage dstImage = RgbaImage::solid(Color(), imgin->size());

        Color c = maskImage.pixels()[2700]; // guess at brightest pixel
        unsigned int rmax = c.r;
        unsigned int gmax = c.g;
        unsigned int bmax = c.b;

        unsigned int bmin = bmax / 10;
        unsigned int gmin = gmax / 10;
        unsigned int rmin = rmax / 10;

        unsigned int bstep = (bmax - bmin) / 128;
        unsigned int gstep = (gmax - gmin) / 128;
        unsigned int rstep = (rmax - rmin) / 128;

        int w = imgin->width();
        int h = imgin->height();
        for (int ydraw = 0; ydraw < h; ++ydraw) {
            for (int xdraw = 0; xdraw < w; ++xdraw) {
                // should go blue -> black -> blue reverse
                // patchy -> solid -> patchy

                if (itemImage[ydraw][xdraw] != Color()) { // check orig item not got blakc pixel
                    Color pixcol = maskImage[ydraw % maskImage.height()][xdraw % maskImage.width()];

                    unsigned int rcur = pixcol.r;
                    unsigned int gcur = pixcol.g;
                    unsigned int bcur = pixcol.b;

                    int steps = (time) % 128;

                    if ((time) % 256 >= 128) { // step down
                        bcur += bstep * (128 - steps);
                        gcur += gstep * (128 - steps);
                        rcur += rstep * (128 - steps);
                    } else { // step up
                        bcur += bstep * steps;
                        gcur += gstep * steps;
                        rcur += rstep * steps;
                    }

                    bcur = std::clamp(bcur, bmin, bmax);
                    gcur = std::clamp(gcur, gmin, gmax);
                    rcur = std::clamp(rcur, rmin, rmax);

                    dstImage[ydraw][xdraw] = Color(rcur, gcur, bcur);
                }
            }
        }

        // draw image
        std::unique_ptr<GraphicsImage> temp = GraphicsImage::Create(std::move(dstImage));
        DrawQuad2D(temp, {x, y});

        DrawTwodVerts();
    }
}

// TODO(pskelton): renderbase
void OpenGLRenderer::DrawIndoorSky(int uFaceID) {
    BLVFace *pFace = &pIndoor->faces[uFaceID];
    if (pFace->vertexIds.empty()) return;

    // TODO(yoctozepto, pskelton): we should probably try to handle these faces as they are otherwise marked as visible (see also BSPRenderer)
    if (!pFace->GetTexture()) return;

    int dimming_level = 0;
    unsigned int uNumVertices = pFace->vertexIds.size();


    // TODO(pskelton): repeated maths could be saved when calculating sky planes
    double rot_to_rads = ((2 * M_PI) / 2048);

    // lowers clouds as party goes up
    float  blv_horizon_height_offset = ((pCamera3D->ViewPlaneDistPixels * pCamera3D->vCameraPos.z)
        / (pCamera3D->ViewPlaneDistPixels + pCamera3D->GetFarClip())
        + (pBLVRenderParams->viewportRect.center().y));

    double cam_y_rot_rad = (double)pCamera3D->_viewPitch * rot_to_rads;

    float depth_to_far_clip = std::cos(pCamera3D->_viewPitch * rot_to_rads) * pCamera3D->GetFarClip();
    float height_to_far_clip = std::sin(pCamera3D->_viewPitch * rot_to_rads) * pCamera3D->GetFarClip();

    float blv_bottom_y_proj = ((pBLVRenderParams->viewportRect.center().y) -
        pCamera3D->ViewPlaneDistPixels /
        (depth_to_far_clip + 0.0000001f) *
        (height_to_far_clip - pCamera3D->vCameraPos.z));

    // rotation vec for sky plane - pitch
    float v_18x = -std::sin((-pCamera3D->_viewPitch + 16) * rot_to_rads);
    float v_18y = 0.0f;
    float v_18z = -std::cos((pCamera3D->_viewPitch + 16) * rot_to_rads);

    float inv_viewplanedist = 1.0f / pCamera3D->ViewPlaneDistPixels;

    RenderVertexSoft originalVertices[50];

    // copy to buff in
    for (unsigned i = 0; i < pFace->vertexIds.size(); ++i) {
        originalVertices[i].vWorldPosition = pIndoor->vertices[pFace->vertexIds[i]];
        originalVertices[i].u = (signed short)pFace->textureUs[i];
        originalVertices[i].v = (signed short)pFace->textureVs[i];
    }

    // clip accurately to camera
    pCamera3D->ClipFaceToFrustum(originalVertices, &uNumVertices, VertexRenderList, pBspRenderer->nodes[0].ViewportNodeFrustum.data());
    if (!uNumVertices) return;

    pCamera3D->ViewTransform(VertexRenderList, uNumVertices);
    pCamera3D->Project(VertexRenderList, uNumVertices, false);

    unsigned _507D30_idx = 0;
    for (; _507D30_idx < uNumVertices; _507D30_idx++) {
        // outbound screen x dist
        float x_dist = inv_viewplanedist * (pBLVRenderParams->viewportRect.center().x - VertexRenderList[_507D30_idx].vWorldViewProj.x);
        // outbound screen y dist
        float y_dist = inv_viewplanedist * (blv_horizon_height_offset - VertexRenderList[_507D30_idx].vWorldViewProj.y);

        // rotate vectors to cam facing
        float skyfinalleft = (SkyBillboard.CamVecLeft_X * x_dist) + (SkyBillboard.CamVecLeft_Z * y_dist) + SkyBillboard.CamVecLeft_Y;
        float skyfinalfront = (SkyBillboard.CamVecFront_X * x_dist) + (SkyBillboard.CamVecFront_Z * y_dist) + SkyBillboard.CamVecFront_Y;

        // pitch rotate sky to get top projection
        float newX = v_18x + v_18y + (v_18z * y_dist);
        float worldviewdepth = -512.0f / newX;

        // offset tex coords
        float texoffset_U = animTimer->time().realtimeSecondsFloat() + ((skyfinalleft * worldviewdepth) / 16.0f);
        VertexRenderList[_507D30_idx].u = texoffset_U / (pFace->GetTexture()->width());
        float texoffset_V = animTimer->time().realtimeSecondsFloat() + ((skyfinalfront * worldviewdepth) / 16.0f);
        VertexRenderList[_507D30_idx].v = texoffset_V / (pFace->GetTexture()->height());

        // this basically acts as texture perspective correction
        VertexRenderList[_507D30_idx]._rhw = worldviewdepth;
    }

    // no clipped polygon so draw and return??
    if (_507D30_idx >= uNumVertices) {
        DrawIndoorSkyPolygon(uNumVertices, pFace->GetTexture(), dimming_level);
        return;
    }
}

void OpenGLRenderer::DrawIndoorSkyPolygon(int uNumVertices, Ptr<GraphicsImage> texture, int dimmingLevel) {
    int texid = texture->renderId().value();

    Colorf uTint = GetActorTintColor(dimmingLevel, 0, VertexRenderList[0].vWorldViewPosition.x, 1, 0).toColorf();
    float scrspace = pCamera3D->GetFarClip();

    float oneon = 1.0f / (pCamera3D->GetNearClip() * 2.0f);
    float oneof = 1.0f / (pCamera3D->GetFarClip());

    // load up poly
    for (int z = 0; z < (uNumVertices - 2); z++) {
        // 123, 134, 145, 156..
        float oneoz = 1.0f / VertexRenderList[0].vWorldViewPosition.x;
        float thisdepth = (oneoz - oneon) / (oneof - oneon);
        // copy first
        ForcePerVertex &v0 = _forcePerVertices.emplace_back();
        v0.pos = Vec3f(VertexRenderList[0].vWorldViewProj.x, VertexRenderList[0].vWorldViewProj.y, thisdepth);
        v0.w = VertexRenderList[0]._rhw;
        v0.texuv = Vec2f(VertexRenderList[0].u, VertexRenderList[0].v);
        v0.texw = 1.0f;
        v0.screenspace = scrspace;
        v0.color = uTint;
        v0.texid = texid;

        // copy other two (z+1)(z+2)
        for (unsigned i = 1; i < 3; ++i) {
            oneoz = 1.0f / VertexRenderList[z + i].vWorldViewPosition.x;
            thisdepth = (oneoz - oneon) / (oneof - oneon);
            ForcePerVertex &v = _forcePerVertices.emplace_back();
            v.pos = Vec3f(VertexRenderList[z + i].vWorldViewProj.x, VertexRenderList[z + i].vWorldViewProj.y, thisdepth);
            v.w = VertexRenderList[z + i]._rhw;
            v.texuv = Vec2f(VertexRenderList[z + i].u, VertexRenderList[z + i].v);
            v.texw = 1.0f;
            v.screenspace = scrspace;
            v.color = uTint;
            v.texid = texid;
        }
    }
}

RgbaImage OpenGLRenderer::MakeViewportScreenshot(const int width, const int height) {
    // TODO(pskelton): should this call drawworld instead??

    bool sceneBegun = _sceneBegunThisFrame;
    bool pausedWorld = _pausedWorld;

    engine->updateCamera();

    BeginScene3D();
    if (uCurrentlyLoadedLevelType == LEVEL_INDOOR) {
        pIndoor->Draw();
    } else if (uCurrentlyLoadedLevelType == LEVEL_OUTDOOR) {
        pOutdoor->Draw();
    }
    DoRenderBillboards_D3D();
    engine->draw_debug_outlines();
    spell_fx_renderer->RenderSpecialEffects();
    if (frameLayout.fullscreenHud) {
        BeginWorldOverlay();
        EndWorldOverlay();
    }

    // TODO(captainurist): subImage().scale()
    RgbaImage sPixels;
    Recti viewport = pViewport;
    Sizei targetSize = outputRender;
    if (frameLayout.isLayered()) {
        targetSize = frameLayout.sceneSize;
        viewport = frameLayout.fullscreenHud ? frameLayout.presentRect : frameLayout.toScene(pViewport);
        sPixels = RgbaImage::uninitialized(targetSize.w, targetSize.h);
        glBindFramebuffer(GL_READ_FRAMEBUFFER, sceneFramebuffer);
        glReadPixels(0, 0, targetSize.w, targetSize.h, GL_RGBA, GL_UNSIGNED_BYTE, sPixels.pixels().data());
        glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
    } else {
        sPixels = ReadScreenPixels();
    }
    float interval_x = static_cast<float>(viewport.w) / width;
    float interval_y = static_cast<float>(viewport.h) / height;

    RgbaImage pPixels = RgbaImage::solid(Color(), width, height);

    if (uCurrentlyLoadedLevelType != LEVEL_NULL) {
        for (int y = 0; y < height; ++y)
            for (int x = 0; x < width; ++x)
                pPixels[y][x] = sPixels[targetSize.h - (y + 1) * interval_y - viewport.y][x * interval_x + viewport.x];
    }

    if (frameLayout.isLayered()) {
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, framebuffer);
        _sceneTargetActive = false;
        SetUIClipRect(clipRect);
    }

    _sceneBegunThisFrame = sceneBegun;
    _pausedWorld = pausedWorld;
    return pPixels;
}

RgbaImage OpenGLRenderer::MakeFullScreenshot() {
    if (!frameLayout.isLayered())
        return flipVertically(ReadScreenPixels());

    const Sizei sceneSize = frameLayout.sceneSize;
    GLint prevDrawFramebuffer = 0;
    GLint prevReadFramebuffer = 0;
    GLint prevViewport[4] = {};
    GLint prevScissor[4] = {};
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &prevDrawFramebuffer);
    glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &prevReadFramebuffer);
    glGetIntegerv(GL_VIEWPORT, prevViewport);
    glGetIntegerv(GL_SCISSOR_BOX, prevScissor);
    bool scissorEnabled = glIsEnabled(GL_SCISSOR_TEST) != GL_FALSE;
    bool depthTestEnabled = glIsEnabled(GL_DEPTH_TEST) != GL_FALSE;
    bool cullFaceEnabled = glIsEnabled(GL_CULL_FACE) != GL_FALSE;
    bool blendEnabled = glIsEnabled(GL_BLEND) != GL_FALSE;
    bool sceneTargetActive = _sceneTargetActive;

    GLuint tempFramebuffer = 0;
    GLuint tempTexture = 0;
    glGenFramebuffers(1, &tempFramebuffer);
    glGenTextures(1, &tempTexture);

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, tempTexture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, sceneSize.w, sceneSize.h, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    glBindTexture(GL_TEXTURE_2D, 0);

    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, tempFramebuffer);
    glFramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tempTexture, 0);
    GL_Check_Framebuffer(__FUNCTION__);

    bool sceneBegun = _lastFrameSceneBegun;
    bool pausedWorld = _lastFramePausedWorld;

    glDisable(GL_SCISSOR_TEST);
    if (frameLayout.fullscreenHud && !sceneBegun) {
        glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
    } else {
        glBindFramebuffer(GL_READ_FRAMEBUFFER, sceneFramebuffer);
        glBlitFramebuffer(0, 0, sceneSize.w, sceneSize.h, 0, 0, sceneSize.w, sceneSize.h, GL_COLOR_BUFFER_BIT, GL_NEAREST);
        glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
    }

    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    if (frameLayout.fullscreenHud) {
        if (!sceneBegun) {
            if (panelsTexture && _panelsLayerUsed)
                drawTextureLayer(panelsTexture, sceneSize, Rectf(0.0f, 0.0f, sceneSize.w, sceneSize.h), Recti(Pointi(0, 0), sceneSize));
            Sizei interfaceSize = interfaceLayerSize();
            drawTextureLayer(framebufferTextures[0], interfaceSize, classicInterfaceSource(), frameLayout.presentRect);
        } else {
            if (pausedWorld) {
                drawDarkOverlay(0.5f);
                glDisable(GL_DEPTH_TEST);
                glDisable(GL_CULL_FACE);
            }
            if (panelsTexture && _panelsLayerUsed)
                drawTextureLayer(panelsTexture, sceneSize, Rectf(0.0f, 0.0f, sceneSize.w, sceneSize.h), Recti(Pointi(0, 0), sceneSize));
            drawTextureLayer(framebufferTextures[0], interfaceLayerSize(), fullscreenInterfaceSource(), Recti(Pointi(0, 0), sceneSize));
        }
    } else {
        drawInterfaceLayer(Recti(Pointi(0, 0), sceneSize));
    }
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    glBindFramebuffer(GL_READ_FRAMEBUFFER, tempFramebuffer);
    RgbaImage result = RgbaImage::uninitialized(sceneSize.w, sceneSize.h);
    glReadPixels(0, 0, sceneSize.w, sceneSize.h, GL_RGBA, GL_UNSIGNED_BYTE, result.pixels().data());

    glBindFramebuffer(GL_READ_FRAMEBUFFER, prevReadFramebuffer);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, prevDrawFramebuffer);
    glDeleteFramebuffers(1, &tempFramebuffer);
    glDeleteTextures(1, &tempTexture);

    glViewport(prevViewport[0], prevViewport[1], prevViewport[2], prevViewport[3]);
    glScissor(prevScissor[0], prevScissor[1], prevScissor[2], prevScissor[3]);
    if (scissorEnabled)
        glEnable(GL_SCISSOR_TEST);
    if (depthTestEnabled)
        glEnable(GL_DEPTH_TEST);
    if (cullFaceEnabled)
        glEnable(GL_CULL_FACE);
    if (!blendEnabled)
        glDisable(GL_BLEND);
    _sceneTargetActive = sceneTargetActive;

    return flipVertically(result);
}

void OpenGLRenderer::BeginDecals() {
    glDisable(GL_CULL_FACE);
    glDepthMask(GL_FALSE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE);

    // gen buffers

    if (!_decalBuffer) {
        _decalBuffer.reset(GL_DYNAMIC_DRAW,
            &DecalVertex::pos,
            &DecalVertex::texuv,
            &DecalVertex::texunit,
            &DecalVertex::color);
    }

    _decalVertices.clear();
}

void OpenGLRenderer::EndDecals() {
    if (_decalVertices.empty()) return;

    _decalBuffer.update(_decalVertices);

    _set_3d_projection_matrix();
    _set_3d_modelview_matrix();

    decalshader.use();

    DecalUniforms uniforms;
    uniforms.projection = projmat;
    uniforms.view = viewmat;
    uniforms.fog = fog;
    uniforms.submit(decalshader);

    glActiveTexture(GL_TEXTURE0);

    std::shared_ptr<GraphicsImage> texture = assets->getBitmap("hwsplat04");
    glBindTexture(GL_TEXTURE_2D, texture->renderId().value());

    _decalBuffer.bind();
    glDrawArrays(GL_TRIANGLES, 0, _decalVertices.size());
    drawcalls++;

    // unload
    decalshader.unuse();
    _decalBuffer.unbind();
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, 0);

    glEnable(GL_CULL_FACE);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
}



void OpenGLRenderer::DrawDecal(Decal *pDecal, float z_bias) {
    if (pDecal->uNumVertices < 3) {
        MM_WARNING("Decal has < 3 vertices");
        return;
    }

    float color_mult = pDecal->Fade_by_time();
    if (color_mult == 0.0f) return;

    // temp - bloodsplat persistance
    // color_mult = 1;

    // load into buffer
    Colorf decalColorMult = pDecal->uColorMultiplier.toColorf();

    for (int z = 0; z < (pDecal->uNumVertices - 2); z++) {
        // 123, 134, 145, 156..
        Colorf uTint = GetActorTintColor(pDecal->DimmingLevel, 0, pDecal->pVertices[0].vWorldViewPosition.x, 0, nullptr).toColorf();

        float uFinalR = uTint.r * color_mult * decalColorMult.r;
        float uFinalG = uTint.g * color_mult * decalColorMult.g;
        float uFinalB = uTint.b * color_mult * decalColorMult.b;

        // copy first
        DecalVertex &v0 = _decalVertices.emplace_back();
        v0.pos = pDecal->pVertices[0].vWorldPosition;
        v0.texuv = Vec2f(pDecal->pVertices[0].u, pDecal->pVertices[0].v);
        v0.texunit = 0;
        v0.color = Colorf(uFinalR, uFinalG, uFinalB, 1.0f);

        // copy other two (z+1)(z+2)
        for (unsigned i = 1; i < 3; ++i) {
            uTint = GetActorTintColor(pDecal->DimmingLevel, 0, pDecal->pVertices[z + i].vWorldViewPosition.x, 0, nullptr).toColorf();
            uFinalR = uTint.r * color_mult * decalColorMult.r;
            uFinalG = uTint.g * color_mult * decalColorMult.g;
            uFinalB = uTint.b * color_mult * decalColorMult.b;

            DecalVertex &v = _decalVertices.emplace_back();
            v.pos = pDecal->pVertices[z + i].vWorldPosition;
            v.texuv = Vec2f(pDecal->pVertices[z + i].u, pDecal->pVertices[z + i].v);
            v.texunit = 0;
            v.color = Colorf(uFinalR, uFinalG, uFinalB, 1.0f);
        }
    }
}

TextureRenderId OpenGLRenderer::CreateTexture(RgbaImageView image, bool mipmapped) {
    assert(image);

    GLuint glId;
    glGenTextures(1, &glId);
    glBindTexture(GL_TEXTURE_2D, glId);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, image.width(), image.height(), 0, GL_RGBA, GL_UNSIGNED_BYTE, image.pixels().data());
    if (mipmapped) {
        glGenerateMipmap(GL_TEXTURE_2D);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    } else {
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    }
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glBindTexture(GL_TEXTURE_2D, 0);

    return TextureRenderId(glId);
}

void OpenGLRenderer::DeleteTexture(TextureRenderId id) {
    if (!id)
        return;

    // Texture ids will be released after swapBuffers(). We might have the passed id saved in the render lists, so
    // can't release it yet.
    _texturesForDeletion.push_back(id.value());
}

// TODO(pskelton): to camera?
void OpenGLRenderer::_set_3d_projection_matrix() {
    float near_clip = pCamera3D->GetNearClip();
    float far_clip = pCamera3D->GetFarClip();

    // build projection matrix with glm
    projmat = glm::perspective(glm::radians(pCamera3D->fov_y_deg), pCamera3D->aspect, near_clip, far_clip);
}

// TODO(pskelton): to camera?
void OpenGLRenderer::_set_3d_modelview_matrix() {
    float camera_x = pCamera3D->vCameraPos.x;
    float camera_y = pCamera3D->vCameraPos.y;
    float camera_z = pCamera3D->vCameraPos.z;

    // build view matrix with glm
    glm::vec3 campos = glm::vec3(camera_x, camera_y, camera_z);
    glm::vec3 eyepos = glm::vec3(camera_x - cosf(2.0f * M_PI * pCamera3D->_viewYaw / 2048.0f),
        camera_y - sinf(2.0f * M_PI * pCamera3D->_viewYaw / 2048.0f),
        camera_z - tanf(2.0f * M_PI * -pCamera3D->_viewPitch / 2048.0f));
    glm::vec3 upvec = glm::vec3(0.0f, 0.0f, 1.0f);

    viewmat = glm::lookAtLH(campos, eyepos, upvec);
}

// TODO(pskelton): to camera?
void OpenGLRenderer::_set_ortho_projection(bool gameviewport) {
    if (!gameviewport) { // project over entire window
        if (frameLayout.fullscreenHud && !_sceneTargetActive) {
            Sizei targetSize = frameLayout.logicalRect.size();
            glViewport(0, 0, targetSize.w, targetSize.h);
            projmat = glm::ortho(float(frameLayout.logicalRect.x), float(frameLayout.logicalRect.x + frameLayout.logicalRect.w),
                                 float(frameLayout.logicalRect.y + frameLayout.logicalRect.h), float(frameLayout.logicalRect.y),
                                 float(-1), float(1));
        } else {
            Sizei targetSize = _sceneTargetActive ? frameLayout.sceneSize : outputRender;
            glViewport(0, 0, targetSize.w, targetSize.h);
            projmat = glm::ortho(float(0), float(outputRender.w), float(outputRender.h), float(0), float(-1), float(1));
        }
    } else { // project to game viewport
        Recti viewport = _sceneTargetActive ? frameLayout.toScene(pViewport) : pViewport;
        int targetHeight = _sceneTargetActive ? frameLayout.sceneSize.h : outputRender.h;
        glViewport(viewport.x, targetHeight - (viewport.y + viewport.h - 1) - 1, viewport.w, viewport.h);
        projmat = glm::ortho(float(pViewport.x), float(pViewport.x + pViewport.w - 1), float(pViewport.y + pViewport.h - 1), float(pViewport.y), float(1), float(-1));
    }
}

// TODO(pskelton): to camera?
void OpenGLRenderer::_set_ortho_modelview() {
    // load identity matrix
    viewmat = glm::mat4x4(1);
}


// ---------------------- terrain -----------------------

static constexpr int WATER_SUBDIVISION = 2; // 2x2 quads per water cell.

/**
 * Encodes distance to the coast into 5 bits. The sqrt spacing gives finer buckets near shore.
 *
 * @param distanceCells             Distance to the coast in terrain cells.
 * @return                          Bucket value in [0, 31].
 */
static int encodeShoreDistanceBucket(float distanceCells) {
    float scaled = std::sqrt(std::max(distanceCells, 0.0f)) * 12.0f;
    return std::clamp(static_cast<int>(std::lround(scaled)), 0, 31);
}

/**
 * @param cells                     Number of terrain cells per side.
 * @param waterCell                 Water mask of size `cells * cells`.
 * @return                          Distance in cells from each terrain vertex to the nearest non-water cell.
 */
static std::vector<float> computeShoreDistance(int cells, const std::vector<uint8_t> &waterCell) {
    const int verts = cells + 1;
    const float diagonal = 1.41421356f;
    std::vector<float> dist(static_cast<size_t>(verts) * verts, 1000000.0f);

    for (int y = 0; y < cells; ++y) {
        for (int x = 0; x < cells; ++x) {
            if (waterCell[x + cells * y])
                continue;
            dist[x + verts * y] = 0.0f;
            dist[x + 1 + verts * y] = 0.0f;
            dist[x + verts * (y + 1)] = 0.0f;
            dist[x + 1 + verts * (y + 1)] = 0.0f;
        }
    }

    // Two-pass chamfer distance transform.
    for (int y = 0; y < verts; ++y) {
        for (int x = 0; x < verts; ++x) {
            float &d = dist[x + verts * y];
            if (x > 0)
                d = std::min(d, dist[x - 1 + verts * y] + 1.0f);
            if (y > 0) {
                d = std::min(d, dist[x + verts * (y - 1)] + 1.0f);
                if (x > 0)
                    d = std::min(d, dist[x - 1 + verts * (y - 1)] + diagonal);
                if (x + 1 < verts)
                    d = std::min(d, dist[x + 1 + verts * (y - 1)] + diagonal);
            }
        }
    }
    for (int y = verts - 1; y >= 0; --y) {
        for (int x = verts - 1; x >= 0; --x) {
            float &d = dist[x + verts * y];
            if (x + 1 < verts)
                d = std::min(d, dist[x + 1 + verts * y] + 1.0f);
            if (y + 1 < verts) {
                d = std::min(d, dist[x + verts * (y + 1)] + 1.0f);
                if (x + 1 < verts)
                    d = std::min(d, dist[x + 1 + verts * (y + 1)] + diagonal);
                if (x > 0)
                    d = std::min(d, dist[x - 1 + verts * (y + 1)] + diagonal);
            }
        }
    }
    return dist;
}

static GLuint uploadGround2D(const RgbaImage &image, GLenum wrap, bool mipmaps) {
    GLuint texture = 0;
    glGenTextures(1, &texture);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, image.width(), image.height(), 0, GL_RGBA, GL_UNSIGNED_BYTE, image.pixels().data());
    if (mipmaps)
        glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, mipmaps ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, wrap);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, wrap);
    glBindTexture(GL_TEXTURE_2D, 0);
    return texture;
}

void OpenGLRenderer::releaseGroundDetail() {
    if (_ground.splat)
        glDeleteTextures(1, &_ground.splat);
    if (_ground.gravel)
        glDeleteTextures(1, &_ground.gravel);
    if (_ground.albedo)
        glDeleteTextures(1, &_ground.albedo);
    if (_ground.normal)
        glDeleteTextures(1, &_ground.normal);
    if (_ground.decals)
        glDeleteTextures(1, &_ground.decals);
    _ground = GroundTextures();
    _groundLoadedMap.clear();
    _groundDecalBuffer.reset();
    _groundDecalVertexCount = 0;
}

void OpenGLRenderer::loadGroundDetail(std::string_view mapFileName) {
    if (!groundDetailSource)
        return;

    const GroundDetail *detail = nullptr;
    try {
        detail = groundDetailSource->groundDetailForMap(mapFileName);
    } catch (const std::exception &e) {
        MM_WARNING("Failed to load ground detail for map '{}': {}.", mapFileName, e.what());
        return;
    }
    if (!detail || detail->materials.size() != 5)
        return;

    try {
        RgbaImage splatImage = png::decode(detail->splatRgbaPng);
        RgbaImage gravelImage = png::decode(detail->gravelPng);
        if (splatImage.size() != Sizei(detail->splatWidth, detail->splatHeight)) {
            MM_WARNING("Ground detail splat PNG has size {}x{}, expected {}x{}. Using classic terrain.",
                       splatImage.width(), splatImage.height(), detail->splatWidth, detail->splatHeight);
            return;
        }
        _ground.splat = uploadGround2D(splatImage, GL_CLAMP_TO_EDGE, true);
        _ground.gravel = uploadGround2D(gravelImage, GL_CLAMP_TO_EDGE, true);

        const int materialCount = 5;
        std::vector<RgbaImage> albedos;
        std::vector<RgbaImage> normals;
        std::vector<RgbaImage> roughness;
        albedos.reserve(materialCount);
        normals.reserve(materialCount);
        roughness.reserve(materialCount);
        for (int i = 0; i < materialCount; i++) {
            albedos.push_back(png::decode(detail->materials[i].albedoPng));
            normals.push_back(png::decode(detail->materials[i].normalPng));
            roughness.push_back(png::decode(detail->materials[i].roughnessPng));
        }
        const Sizei materialSize = albedos[0].size();
        for (int i = 0; i < materialCount; i++) {
            if (albedos[i].size() != materialSize || normals[i].size() != materialSize || roughness[i].size() != materialSize) {
                MM_WARNING("Ground detail material '{}' has mismatched PNG sizes. Using classic terrain.", detail->materials[i].name);
                releaseGroundDetail();
                return;
            }
            _ground.tileUnits[i] = detail->materials[i].tileMeters * 100.0f;
        }

        const size_t layerPixels = static_cast<size_t>(materialSize.w) * materialSize.h;
        std::vector<Color> albedoLayers(layerPixels * materialCount);
        std::vector<Color> normalLayers(layerPixels * materialCount);
        for (int i = 0; i < materialCount; i++) {
            for (int y = 0; y < materialSize.h; y++) {
                const int srcY = materialSize.h - 1 - y;
                const std::span<const Color> albLine = albedos[i][srcY];
                const std::span<const Color> nrmLine = normals[i][srcY];
                const std::span<const Color> roughLine = roughness[i][srcY];
                Color *dstAlb = albedoLayers.data() + layerPixels * i + static_cast<size_t>(y) * materialSize.w;
                Color *dstNrm = normalLayers.data() + layerPixels * i + static_cast<size_t>(y) * materialSize.w;
                for (int x = 0; x < materialSize.w; x++) {
                    dstAlb[x] = Color(albLine[x].r, albLine[x].g, albLine[x].b, roughLine[x].r);
                    dstNrm[x] = Color(nrmLine[x].r, nrmLine[x].g, nrmLine[x].b, 255);
                }
            }
        }

        glGenTextures(1, &_ground.albedo);
        glBindTexture(GL_TEXTURE_2D_ARRAY, _ground.albedo);
        glTexImage3D(GL_TEXTURE_2D_ARRAY, 0, GL_RGBA8, materialSize.w, materialSize.h, materialCount, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        for (int i = 0; i < materialCount; i++)
            glTexSubImage3D(GL_TEXTURE_2D_ARRAY, 0, 0, 0, i, materialSize.w, materialSize.h, 1, GL_RGBA, GL_UNSIGNED_BYTE,
                            albedoLayers.data() + layerPixels * i);
        glGenerateMipmap(GL_TEXTURE_2D_ARRAY);
        glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_T, GL_REPEAT);

        glGenTextures(1, &_ground.normal);
        glBindTexture(GL_TEXTURE_2D_ARRAY, _ground.normal);
        glTexImage3D(GL_TEXTURE_2D_ARRAY, 0, GL_RGBA8, materialSize.w, materialSize.h, materialCount, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        for (int i = 0; i < materialCount; i++)
            glTexSubImage3D(GL_TEXTURE_2D_ARRAY, 0, 0, 0, i, materialSize.w, materialSize.h, 1, GL_RGBA, GL_UNSIGNED_BYTE,
                            normalLayers.data() + layerPixels * i);
        glGenerateMipmap(GL_TEXTURE_2D_ARRAY);
        glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_T, GL_REPEAT);
        glBindTexture(GL_TEXTURE_2D_ARRAY, 0);

        // Decal layers and projected decal mesh.
        std::array<int, 4> layerIndex = {-1, -1, -1, -1};
        std::array<const GroundDecalLayerDef *, 4> layerDefs = {};
        std::vector<RgbaImage> decalImages;
        for (const GroundDecalLayerDef &layer : detail->decals) {
            if (layer.layer < 0 || layer.layer > 3 || layerIndex[layer.layer] >= 0)
                continue;
            decalImages.push_back(png::decode(layer.png));
            layerIndex[layer.layer] = static_cast<int>(decalImages.size()) - 1;
            layerDefs[layer.layer] = &layer;
        }
        if (!decalImages.empty()) {
            const Sizei decalSize = decalImages[0].size();
            bool decalSizesOk = true;
            for (const RgbaImage &image : decalImages) {
                if (image.size() != decalSize) {
                    decalSizesOk = false;
                    break;
                }
            }
            if (decalSizesOk) {
                const int layerCount = static_cast<int>(decalImages.size());
                const size_t decalPixels = static_cast<size_t>(decalSize.w) * decalSize.h;
                std::vector<Color> decalLayers(decalPixels * layerCount);
                for (int i = 0; i < layerCount; i++) {
                    for (int y = 0; y < decalSize.h; y++) {
                        const std::span<const Color> line = decalImages[i][decalSize.h - 1 - y];
                        std::copy(line.begin(), line.end(), decalLayers.begin() + decalPixels * i + static_cast<size_t>(y) * decalSize.w);
                    }
                }
                glGenTextures(1, &_ground.decals);
                glBindTexture(GL_TEXTURE_2D_ARRAY, _ground.decals);
                glTexImage3D(GL_TEXTURE_2D_ARRAY, 0, GL_RGBA8, decalSize.w, decalSize.h, layerCount, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
                for (int i = 0; i < layerCount; i++)
                    glTexSubImage3D(GL_TEXTURE_2D_ARRAY, 0, 0, 0, i, decalSize.w, decalSize.h, 1, GL_RGBA, GL_UNSIGNED_BYTE,
                                    decalLayers.data() + decalPixels * i);
                glGenerateMipmap(GL_TEXTURE_2D_ARRAY);
                glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
                glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
                glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
                glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
                glBindTexture(GL_TEXTURE_2D_ARRAY, 0);
                _ground.decalLayerCount = layerCount;

                if (pOutdoor) {
                    const int cells = pOutdoor->pTerrain.cellCount();
                    std::vector<GroundDecalVertex> decalVertices;
                    for (const GroundDecalPlacement &placement : detail->placements) {
                        if (placement.layer < 0 || placement.layer > 3)
                            continue;
                        int texLayer = layerIndex[placement.layer];
                        if (texLayer < 0)
                            continue;
                        const GroundDecalLayerDef &layerDef = *layerDefs[placement.layer];
                        const float width = layerDef.widthMeters * 100.0f * placement.scale;
                        const float height = layerDef.heightMeters * 100.0f * placement.scale;
                        if (width <= 0.0f || height <= 0.0f || placement.opacity <= 0.0f)
                            continue;
                        const Pointi centerGrid = worldToGrid(Vec3f(placement.position.x, placement.position.y, 0.0f));
                        if (centerGrid.x < 0 || centerGrid.x >= cells || centerGrid.y < 0 || centerGrid.y >= cells)
                            continue;
                        if (pOutdoor->pTerrain.isWaterOrShoreByGrid(centerGrid))
                            continue;

                        const float headingRad = placement.rotationDeg * static_cast<float>(M_PI) / 180.0f;
                        const float fx = std::cos(headingRad);
                        const float fy = std::sin(headingRad);
                        const float rx = std::sin(headingRad);
                        const float ry = -std::cos(headingRad);
                        const int segX = std::max(2, static_cast<int>(std::ceil(width / 55.0f)));
                        const int segY = std::max(2, static_cast<int>(std::ceil(height / 55.0f)));
                        const int stride = segX + 1;
                        std::vector<GroundDecalVertex> grid(static_cast<size_t>(stride) * (segY + 1));
                        bool inside = true;
                        for (int j = 0; j <= segY && inside; j++) {
                            const float v = static_cast<float>(j) / segY;
                            for (int i = 0; i <= segX; i++) {
                                const float u = static_cast<float>(i) / segX;
                                const float lx = (u - 0.5f) * width;
                                const float ly = (v - 0.5f) * height;
                                const float wx = placement.position.x + rx * lx + fx * ly;
                                const float wy = placement.position.y + ry * lx + fy * ly;
                                const Pointi gridPos = worldToGrid(Vec3f(wx, wy, 0.0f));
                                if (gridPos.x < 0 || gridPos.x >= cells || gridPos.y < 0 || gridPos.y >= cells) {
                                    inside = false;
                                    break;
                                }
                                const float z = pOutdoor->pTerrain.heightByPos(Vec3f(wx, wy, 0.0f)) + 1.2f;
                                const float eps = 48.0f;
                                const float zxp = pOutdoor->pTerrain.heightByPos(Vec3f(wx + eps, wy, 0.0f));
                                const float zxm = pOutdoor->pTerrain.heightByPos(Vec3f(wx - eps, wy, 0.0f));
                                const float zyp = pOutdoor->pTerrain.heightByPos(Vec3f(wx, wy + eps, 0.0f));
                                const float zym = pOutdoor->pTerrain.heightByPos(Vec3f(wx, wy - eps, 0.0f));
                                Vec3f normal(-(zxp - zxm) / (2.0f * eps), -(zyp - zym) / (2.0f * eps), 1.0f);
                                normal = normal / normal.length();
                                GroundDecalVertex &vertex = grid[i + j * stride];
                                vertex.pos = Vec3f(wx, wy, z);
                                vertex.normal = normal;
                                vertex.texuv = Vec2f(u, v);
                                vertex.layer = static_cast<float>(texLayer);
                                vertex.opacity = placement.opacity;
                            }
                        }
                        if (!inside)
                            continue;
                        for (int j = 0; j < segY; j++) {
                            for (int i = 0; i < segX; i++) {
                                const GroundDecalVertex &a = grid[i + j * stride];
                                const GroundDecalVertex &b = grid[(i + 1) + j * stride];
                                const GroundDecalVertex &c = grid[(i + 1) + (j + 1) * stride];
                                const GroundDecalVertex &d = grid[i + (j + 1) * stride];
                                decalVertices.push_back(a);
                                decalVertices.push_back(b);
                                decalVertices.push_back(c);
                                decalVertices.push_back(a);
                                decalVertices.push_back(c);
                                decalVertices.push_back(d);
                            }
                        }
                    }
                    if (!decalVertices.empty()) {
                        _groundDecalBuffer.reset(GL_STATIC_DRAW, &GroundDecalVertex::pos, &GroundDecalVertex::normal,
                                                 &GroundDecalVertex::texuv, &GroundDecalVertex::layer, &GroundDecalVertex::opacity);
                        _groundDecalBuffer.update(decalVertices);
                        _groundDecalVertexCount = static_cast<GLsizei>(decalVertices.size());
                    }
                }
            }
        }

        _ground.origin = detail->origin;
        _ground.size = detail->size;
        _ground.cellUnits = detail->cellMeters * 100.0f;
        _ground.valid = true;
        MM_INFO("Ground detail loaded for '{}': {} materials, {} decal placements, {} decal vertices.",
                mapFileName, detail->materials.size(), detail->placements.size(), _groundDecalVertexCount);
    } catch (const std::exception &e) {
        MM_WARNING("Failed to load ground detail for map '{}': {}. Using classic terrain.", mapFileName, e.what());
        releaseGroundDetail();
    }
}

void OpenGLRenderer::drawGroundDecals(const TerrainUniforms &terrainUniforms) {
    if (!_ground.valid || !_ground.decals || _groundDecalVertexCount <= 0)
        return;

    GroundDecalUniforms uniforms;
    uniforms.projection = terrainUniforms.projection;
    uniforms.view = terrainUniforms.view;
    uniforms.cameraPos = terrainUniforms.cameraPos;
    uniforms.fog = terrainUniforms.fog;
    uniforms.gamma = terrainUniforms.gamma;
    uniforms.sun = terrainUniforms.sun;
    uniforms.pointLights = terrainUniforms.pointLights;
    uniforms.numPointLights = terrainUniforms.numPointLights;

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
    glEnable(GL_POLYGON_OFFSET_FILL);
    glPolygonOffset(-2.0f, -2.0f);
    glDisable(GL_CULL_FACE);

    glActiveTexture(GL_TEXTURE0 + uniforms.decalArray);
    glBindTexture(GL_TEXTURE_2D_ARRAY, _ground.decals);

    grounddecalshader.use();
    uniforms.submit(grounddecalshader);
    _groundDecalBuffer.bind();
    glDrawArrays(GL_TRIANGLES, 0, _groundDecalVertexCount);
    drawcalls++;
    OpenGLVertexBuffer<GroundDecalVertex>::unbind();
    grounddecalshader.unuse();

    glActiveTexture(GL_TEXTURE0 + uniforms.decalArray);
    glBindTexture(GL_TEXTURE_2D_ARRAY, 0);
    glActiveTexture(GL_TEXTURE0);
    glDisable(GL_POLYGON_OFFSET_FILL);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glEnable(GL_CULL_FACE);
}

void OpenGLRenderer::DrawOutdoorTerrain() {
    // shader version
    // draws entire terrain in one go at the moment
    // textures must all be square and same size
    // terrain is static and verts only submitted once on VAO creation

    // face culling
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glFrontFace(GL_CCW);

    // camera matrices
    _set_3d_projection_matrix();
    _set_3d_modelview_matrix();

    int cells = pOutdoor->pTerrain.cellCount();
    int verts = cells + 1;

    std::string currentMapName;
    if (engine && pMapTable && engine->_currentLoadedMapId != MAP_INVALID)
        currentMapName = pMapTable->pInfos[engine->_currentLoadedMapId].fileName;
    if (currentMapName != _groundLoadedMap) {
        releaseGroundDetail();
        _groundLoadedMap = currentMapName;
        if (groundDetailSource && !currentMapName.empty())
            loadGroundDetail(currentMapName);
    }

    // TODO(pskelton): move this to map loading
    // generate array and populate data
    if (!_terrainOpaqueBuffer) {
        std::vector<RenderVertexSoft> pTerrainVertices(verts * verts);

        // generate vertex locations
        for (int y = 0; y < verts; ++y)
            for (int x = 0; x < verts; ++x)
                pTerrainVertices[y * verts + x].vWorldPosition = pOutdoor->pTerrain.vertexByGridUnsafe({x, y}).toFloat();

        // water cell mask and vertex distance to the coast for the water pass
        std::vector<uint8_t> waterCell(static_cast<size_t>(cells) * cells, 0);
        int waterCellCount = 0;
        for (int y = 0; y < cells; ++y) {
            for (int x = 0; x < cells; ++x) {
                const auto &tile = pOutdoor->pTerrain.tileDataByGrid({x, y});
                bool isWater = (tile.textureName == "wtrtyl");
                waterCell[x + cells * y] = isWater ? 1 : 0;
                if (isWater)
                    waterCellCount++;
            }
        }
        std::vector<float> shoreDistance = computeShoreDistance(cells, waterCell);

        // reserve first 7 layers for water tiles in unit 0
        std::shared_ptr<GraphicsImage> wtrtexture = assets->getBitmap("HDWTR000");
        terraintexturesizes[0] = wtrtexture->width();

        for (int buff = 0; buff < 7; buff++) {
            std::string container_name = fmt::format("HDWTR{:03}", buff);
            terraintexmap.insert(std::make_pair(container_name, terraintexmap.size()));
            numterraintexloaded[0]++;
        }

        _terrainVertices.resize(static_cast<size_t>(cells) * cells * 6);
        std::vector<ShaderVertex> opaqueVertices;
        opaqueVertices.reserve(static_cast<size_t>(cells) * cells * 6);
        std::vector<TerrainWaterVertex> waterVertices;
        waterVertices.reserve(static_cast<size_t>(waterCellCount) * WATER_SUBDIVISION * WATER_SUBDIVISION * 6);
        _terrainWaterMinZ = std::numeric_limits<float>::max();

        for (int y = 0; y < cells; ++y) {
            for (int x = 0; x < cells; ++x) {
                // each cell has two triangles - each tri has 3 verts

                // first find all required textures for terrain and add to map
                const auto &tile = pOutdoor->pTerrain.tileDataByGrid({x, y});
                int tileunit = 0;
                int tilelayer = 0;
                bool isWater = waterCell[x + cells * y] != 0;

                // check if tile->name is already in list
                auto mapiter = terraintexmap.find(tile.textureName);
                if (mapiter != terraintexmap.end()) {
                    // if so, extract unit and layer
                    int unitlayer = mapiter->second;
                    tilelayer = unitlayer & 0xFF;
                    tileunit = (unitlayer & 0xFF00) >> 8;
                } else if (isWater) {
                    // water tile
                    tilelayer = 0;
                } else {
                    // else need to add it
                    std::shared_ptr<GraphicsImage> thistexture = assets->getBitmap(tile.textureName, tile.flags & TILE_GENERATED_TRANSITION);
                    int width = thistexture->width();
                    // check size to see what unit it needs
                    int i;
                    for (i = 0; i < 8; i++)
                        if (terraintexturesizes[i] == width || terraintexturesizes[i] == 0)
                            break;

                    if (i == 8) {
                        MM_WARNING("Texture unit full - draw terrain!");
                        tileunit = 0;
                        tilelayer = 0;
                    } else {
                        if (terraintexturesizes[i] == 0) terraintexturesizes[i] = width;
                        tileunit = i;
                        tilelayer = numterraintexloaded[i];

                        // encode unit and layer together
                        int encode = (tileunit << 8) | tilelayer;

                        if (numterraintexloaded[i] < 256) {
                            // intsert into tex map
                            terraintexmap.insert(std::make_pair(tile.textureName, encode));
                            numterraintexloaded[i]++;
                        } else {
                            MM_WARNING("Texture layer full - draw terrain!");
                            tileunit = 0;
                            tilelayer = 0;
                        }
                    }
                }

                // next calculate all vertices vertices
                const auto &[norm, norm2] = pOutdoor->pTerrain.normalsByGridUnsafe({x, y});

                // bit 0 = water cell, bits 1..5 = shore distance bucket, bits 8..10 = texture unit
                int baseAttrib = isWater ? 0x1 : (tileunit << 8);
                auto terrainAttrib = [&](int vx, int vy) -> GLfloat {
                    int value = baseAttrib;
                    if (isWater)
                        value |= encodeShoreDistanceBucket(shoreDistance[vx + verts * vy]) << 1;
                    return static_cast<GLfloat>(value);
                };

                size_t cellBase = static_cast<size_t>(x + (cells * y)) * 6;

                // calc each vertex
                // [0] - x,y        n1
                _terrainVertices[cellBase].pos = pTerrainVertices[y * verts + x].vWorldPosition;
                _terrainVertices[cellBase].texuv = Vec2f(0, 0);
                _terrainVertices[cellBase].texturelayer = tilelayer;
                _terrainVertices[cellBase].normal = norm;
                _terrainVertices[cellBase].attribs = terrainAttrib(x, y);

                // [1] - x+1,y+1    n1
                _terrainVertices[cellBase + 1].pos = pTerrainVertices[(y + 1) * verts + x + 1].vWorldPosition;
                _terrainVertices[cellBase + 1].texuv = Vec2f(1, 1);
                _terrainVertices[cellBase + 1].texturelayer = tilelayer;
                _terrainVertices[cellBase + 1].normal = norm;
                _terrainVertices[cellBase + 1].attribs = terrainAttrib(x + 1, y + 1);

                // [2] - x+1,y      n1
                _terrainVertices[cellBase + 2].pos = pTerrainVertices[y * verts + x + 1].vWorldPosition;
                _terrainVertices[cellBase + 2].texuv = Vec2f(1, 0);
                _terrainVertices[cellBase + 2].texturelayer = tilelayer;
                _terrainVertices[cellBase + 2].normal = norm;
                _terrainVertices[cellBase + 2].attribs = terrainAttrib(x + 1, y);

                // [3] - x,y        n2
                _terrainVertices[cellBase + 3].pos = pTerrainVertices[y * verts + x].vWorldPosition;
                _terrainVertices[cellBase + 3].texuv = Vec2f(0, 0);
                _terrainVertices[cellBase + 3].texturelayer = tilelayer;
                _terrainVertices[cellBase + 3].normal = norm2;
                _terrainVertices[cellBase + 3].attribs = terrainAttrib(x, y);

                // [4] - x,y+1      n2
                _terrainVertices[cellBase + 4].pos = pTerrainVertices[(y + 1) * verts + x].vWorldPosition;
                _terrainVertices[cellBase + 4].texuv = Vec2f(0, 1);
                _terrainVertices[cellBase + 4].texturelayer = tilelayer;
                _terrainVertices[cellBase + 4].normal = norm2;
                _terrainVertices[cellBase + 4].attribs = terrainAttrib(x, y + 1);

                // [5] - x+1,y+1    n2
                _terrainVertices[cellBase + 5].pos = pTerrainVertices[(y + 1) * verts + x + 1].vWorldPosition;
                _terrainVertices[cellBase + 5].texuv = Vec2f(1, 1);
                _terrainVertices[cellBase + 5].texturelayer = tilelayer;
                _terrainVertices[cellBase + 5].normal = norm2;
                _terrainVertices[cellBase + 5].attribs = terrainAttrib(x + 1, y + 1);

                if (!isWater) {
                    for (int i = 0; i < 6; ++i)
                        opaqueVertices.push_back(_terrainVertices[cellBase + i]);
                } else {
                    const Vec3f &p00 = pTerrainVertices[y * verts + x].vWorldPosition;
                    const Vec3f &p10 = pTerrainVertices[y * verts + x + 1].vWorldPosition;
                    const Vec3f &p01 = pTerrainVertices[(y + 1) * verts + x].vWorldPosition;
                    const Vec3f &p11 = pTerrainVertices[(y + 1) * verts + x + 1].vWorldPosition;
                    const float d00 = shoreDistance[x + verts * y];
                    const float d10 = shoreDistance[x + 1 + verts * y];
                    const float d01 = shoreDistance[x + verts * (y + 1)];
                    const float d11 = shoreDistance[x + 1 + verts * (y + 1)];

                    std::array<TerrainWaterVertex, (WATER_SUBDIVISION + 1) * (WATER_SUBDIVISION + 1)> lattice;
                    for (int j = 0; j <= WATER_SUBDIVISION; ++j) {
                        float v = static_cast<float>(j) / WATER_SUBDIVISION;
                        for (int i = 0; i <= WATER_SUBDIVISION; ++i) {
                            float u = static_cast<float>(i) / WATER_SUBDIVISION;
                            Vec3f nearBottom = p00 * (1.0f - u) + p10 * u;
                            Vec3f nearTop = p01 * (1.0f - u) + p11 * u;
                            float dist = (d00 * (1.0f - u) + d10 * u) * (1.0f - v) + (d01 * (1.0f - u) + d11 * u) * v;
                            TerrainWaterVertex &vertex = lattice[i + j * (WATER_SUBDIVISION + 1)];
                            vertex.pos = nearBottom * (1.0f - v) + nearTop * v;
                            vertex.attribs = static_cast<float>(baseAttrib | (encodeShoreDistanceBucket(dist) << 1));
                            _terrainWaterMinZ = std::min(_terrainWaterMinZ, vertex.pos.z);
                        }
                    }
                    for (int j = 0; j < WATER_SUBDIVISION; ++j) {
                        for (int i = 0; i < WATER_SUBDIVISION; ++i) {
                            const TerrainWaterVertex &a = lattice[i + j * (WATER_SUBDIVISION + 1)];
                            const TerrainWaterVertex &b = lattice[(i + 1) + (j + 1) * (WATER_SUBDIVISION + 1)];
                            const TerrainWaterVertex &c = lattice[(i + 1) + j * (WATER_SUBDIVISION + 1)];
                            const TerrainWaterVertex &d = lattice[i + (j + 1) * (WATER_SUBDIVISION + 1)];
                            waterVertices.push_back(a);
                            waterVertices.push_back(b);
                            waterVertices.push_back(c);
                            waterVertices.push_back(a);
                            waterVertices.push_back(d);
                            waterVertices.push_back(b);
                        }
                    }
                }
            }
        }

        // generate VAO/VBO
        _terrainOpaqueBuffer.reset(GL_STATIC_DRAW,
            &ShaderVertex::pos, &ShaderVertex::texuv, &ShaderVertex::texturelayer,
            &ShaderVertex::normal, &ShaderVertex::attribs);
        _terrainOpaqueBuffer.update(opaqueVertices);
        _terrainOpaqueVertexCount = static_cast<GLsizei>(opaqueVertices.size());

        if (!waterVertices.empty()) {
            // nullptr leaves texuv/layer/normal disabled, the water vertices only carry pos and attribs
            _terrainWaterBuffer.reset(GL_STATIC_DRAW,
                &TerrainWaterVertex::pos, nullptr, nullptr, nullptr, &TerrainWaterVertex::attribs);
            _terrainWaterBuffer.update(waterVertices);
            _terrainWaterVertexCount = static_cast<GLsizei>(waterVertices.size());
        } else {
            _terrainWaterVertexCount = 0;
            _terrainWaterMinZ = 0.0f;
        }

        // texture set up - load in all previously found
        for (int unit = 0; unit < 8; unit++) {
            assert(numterraintexloaded[unit] <= 256);
            // skip if textures are empty
            if (numterraintexloaded[unit] == 0) continue;

            glGenTextures(1, &terraintextures[unit]);
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D_ARRAY, terraintextures[unit]);

            // create blank memory for later texture submission
            glTexImage3D(GL_TEXTURE_2D_ARRAY, 0, GL_RGBA8, terraintexturesizes[unit], terraintexturesizes[unit], numterraintexloaded[unit], 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);

            // loop through texture map
            std::map<std::string, int>::iterator it = terraintexmap.begin();
            while (it != terraintexmap.end()) {
                int comb = it->second;
                int tlayer = comb & 0xFF;
                int tunit = (comb & 0xFF00) >> 8;

                if (tunit == unit) {
                    // get texture
                    std::shared_ptr<GraphicsImage> texture = assets->getBitmap(it->first, it->first.starts_with("generated")); // TODO(captainurist): terrible, terrible hack, redo this.
                    // send texture data to gpu
                    glTexSubImage3D(GL_TEXTURE_2D_ARRAY,
                        0,
                        0, 0, tlayer,
                        terraintexturesizes[unit], terraintexturesizes[unit], 1,
                        GL_RGBA,
                        GL_UNSIGNED_BYTE,
                        texture->rgba().pixels().data());
                }

                it++;
            }

            // last texture setups
            glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glGenerateMipmap(GL_TEXTURE_2D_ARRAY);
        }
    }

/////////////////////////////////////////////////////
    // actual drawing

    // terrain debug
    if (config->debug.Terrain.value())
        // TODO: OpenGL ES doesn't provide wireframe functionality so enable it only for classic OpenGL for now
        if (!OpenGLES)
            glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);

    // load texture arrays in - we only use unit 0 for water and unit 1 for tiles for time being
    for (int unit = 0; unit < 8; unit++) {
        // skip if textures are empty
        if (numterraintexloaded[unit] > 0) {
            glActiveTexture(GL_TEXTURE0 + unit);
            glBindTexture(GL_TEXTURE_2D_ARRAY, terraintextures[unit]);
        }
    }

    if (_ground.valid) {
        glActiveTexture(GL_TEXTURE0 + 8);
        glBindTexture(GL_TEXTURE_2D, _ground.splat);
        glActiveTexture(GL_TEXTURE0 + 9);
        glBindTexture(GL_TEXTURE_2D, _ground.gravel);
        glActiveTexture(GL_TEXTURE0 + 10);
        glBindTexture(GL_TEXTURE_2D_ARRAY, _ground.albedo);
        glActiveTexture(GL_TEXTURE0 + 11);
        glBindTexture(GL_TEXTURE_2D_ARRAY, _ground.normal);
    }

    // load terrain verts
    _terrainOpaqueBuffer.bind();

    // use the terrain shader
    terrainshader.use();

    // set base uniforms
    TerrainUniforms uniforms;
    uniforms.projection = projmat;
    uniforms.view = viewmat;
    uniforms.cameraPos = Vec3f(pCamera3D->vCameraPos.x, pCamera3D->vCameraPos.y, pCamera3D->vCameraPos.z);
    uniforms.fog = fog;
    uniforms.gamma = gamma;
    uniforms.waterTime = animTimer->time().realtimeSecondsFloat();
    uniforms.groundEnabled = _ground.valid ? 1 : 0;
    if (_ground.valid) {
        uniforms.groundOrigin = _ground.origin;
        uniforms.groundSize = _ground.size;
        uniforms.groundCell = _ground.cellUnits;
        uniforms.groundTileUnits = _ground.tileUnits;
    }

    // sun lighting stuff
    float ambient = pParty->uCurrentMinute + pParty->uCurrentHour * 60.0; // 0 - > 1439
    ambient = 0.15 + (sinf(((ambient - 360.0) * 2 * M_PI) / 1440) + 1) * 0.27;
    float diffuseon = pWeather->bNight ? 0 : 1;

    uniforms.sun.direction = pOutdoor->vSunlight;
    uniforms.sun.ambient = Colorf(ambient, ambient, ambient);
    uniforms.sun.diffuse = Colorf(diffuseon * (ambient + 0.3), diffuseon * (ambient + 0.3), diffuseon * (ambient + 0.3));
    uniforms.sun.specular = Colorf(0.0f, 0.0f, 0.0f);

    // red colouring
    if (pParty->armageddon_timer) {
        uniforms.sun.ambient = Colorf(1.0f, 0.0f, 0.0f);
        uniforms.sun.diffuse = Colorf(1.0f, 0.0f, 0.0f);
        uniforms.sun.specular = Colorf(0.0f, 0.0f, 0.0f);
    }

    // Sea colouring
    if (engine->IsUnderwater()) {
        Colorf sea = colorTable.Eucalyptus.toColorf();
        uniforms.sun.ambient = Colorf(sea.r * ambient, sea.g * ambient, sea.b * ambient);
        uniforms.sun.diffuse = Colorf(sea.r * (ambient + 0.3), sea.g * (ambient + 0.3), sea.b * (ambient + 0.3));
    }

    // TODO(pskelton): this should be a separate function
    // rest of lights stacking
    int num_lights = 0;

    // get party torchlight as priority - can be radius == 0
    if (pMobileLightsStack->uNumLightsActive >= 1) {
        MobileLight &test = pMobileLightsStack->pLights[0];
        Colorf color = test.uLightColor.toColorf();

        uniforms.pointLights[num_lights].type = 2.0f;
        uniforms.pointLights[num_lights].position = test.vPosition;
        uniforms.pointLights[num_lights].ambient = color;
        uniforms.pointLights[num_lights].diffuse = color;
        uniforms.pointLights[num_lights].specular = Colorf(0.0f, 0.0f, 0.0f);
        uniforms.pointLights[num_lights].radius = test.uRadius;
        num_lights++;
    }

    for (int i = 0; i < pStationaryLightsStack->uNumLightsActive; ++i) {
        // maximum 20 lights sent to shader at the moment
        // TODO(pskelton): make this configurable - also lights should be sorted by distance so nearest are used first
        if (num_lights >= 20) break;

        StationaryLight &test = pStationaryLightsStack->pLights[i];
        Colorf color = test.uLightColor.toColorf();

        uniforms.pointLights[num_lights].type = 1.0f;
        uniforms.pointLights[num_lights].position = test.vPosition;
        uniforms.pointLights[num_lights].ambient = color;
        uniforms.pointLights[num_lights].diffuse = color;
        uniforms.pointLights[num_lights].specular = color;
        uniforms.pointLights[num_lights].radius = test.uRadius;
        num_lights++;
    }

    // mobile
    for (int i = 1; i < pMobileLightsStack->uNumLightsActive; ++i) {
        // maximum 20 lights sent to shader at the moment
        // TODO(pskelton): make this configurable - also lights should be sorted by distance so nearest are used first
        if (num_lights >= 20) break;

        MobileLight &test = pMobileLightsStack->pLights[i];
        if (!IsSphereInFrustum(test.vPosition, test.uRadius)) continue;

        Colorf color = test.uLightColor.toColorf();

        uniforms.pointLights[num_lights].type = 2.0f;
        uniforms.pointLights[num_lights].position = test.vPosition;
        uniforms.pointLights[num_lights].ambient = color;
        uniforms.pointLights[num_lights].diffuse = color;
        uniforms.pointLights[num_lights].specular = color;
        uniforms.pointLights[num_lights].radius = test.uRadius;
        num_lights++;
    }

    uniforms.numPointLights = num_lights;
    uniforms.submit(terrainshader);

    glDrawArrays(GL_TRIANGLES, 0, _terrainOpaqueVertexCount);
    drawcalls++;

    if (_terrainWaterBuffer && _terrainWaterVertexCount > 0) {
        bool blendWasEnabled = glIsEnabled(GL_BLEND) != GL_FALSE;
        bool depthTestWasEnabled = glIsEnabled(GL_DEPTH_TEST) != GL_FALSE;
        GLboolean depthMaskWasEnabled = GL_TRUE;
        glGetBooleanv(GL_DEPTH_WRITEMASK, &depthMaskWasEnabled);
        GLint blendSrcRGB = GL_SRC_ALPHA;
        GLint blendDstRGB = GL_ONE_MINUS_SRC_ALPHA;
        GLint blendSrcAlpha = GL_SRC_ALPHA;
        GLint blendDstAlpha = GL_ONE_MINUS_SRC_ALPHA;
        glGetIntegerv(GL_BLEND_SRC_RGB, &blendSrcRGB);
        glGetIntegerv(GL_BLEND_DST_RGB, &blendDstRGB);
        glGetIntegerv(GL_BLEND_SRC_ALPHA, &blendSrcAlpha);
        glGetIntegerv(GL_BLEND_DST_ALPHA, &blendDstAlpha);

        // waves rise above the rest height, keep the surface visible when the camera is under it
        bool cameraBelowSurface = uniforms.cameraPos.z < _terrainWaterMinZ + 16.0f;

        glEnable(GL_DEPTH_TEST);
        glDepthMask(GL_TRUE);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        if (cameraBelowSurface)
            glDisable(GL_CULL_FACE);

        _terrainWaterBuffer.bind();
        glDrawArrays(GL_TRIANGLES, 0, _terrainWaterVertexCount);
        drawcalls++;

        if (cameraBelowSurface)
            glEnable(GL_CULL_FACE);
        if (!blendWasEnabled)
            glDisable(GL_BLEND);
        glBlendFuncSeparate(static_cast<GLenum>(blendSrcRGB), static_cast<GLenum>(blendDstRGB),
                            static_cast<GLenum>(blendSrcAlpha), static_cast<GLenum>(blendDstAlpha));
        glDepthMask(depthMaskWasEnabled);
        if (!depthTestWasEnabled)
            glDisable(GL_DEPTH_TEST);
    }

    // unload
    terrainshader.unuse();
    drawGroundDecals(uniforms);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, 0);

    //end terrain debug
    if (config->debug.Terrain.value())
        // TODO: OpenGL ES doesn't provide wireframe functionality so enable it only for classic OpenGL for now
        if (!OpenGLES)
            glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);

    // stack new decals onto terrain faces ////////////////////////////////////////////////
    // TODO(pskelton): clean up and move to seperate function in decal builder
    if (!decal_builder->bloodsplat_container->uNumBloodsplats) return;
    unsigned int NumBloodsplats = decal_builder->bloodsplat_container->uNumBloodsplats;

    // loop over blood to lay
    for (unsigned i = 0; i < NumBloodsplats; ++i) {
        // approx location of bloodsplat
        Vec2i gridPos = worldToGrid(decal_builder->bloodsplat_container->pBloodsplats_to_apply[i].pos);
        // use terrain squares in block surrounding to try and stack faces

        int scope = std::ceil(decal_builder->bloodsplat_container->pBloodsplats_to_apply[i].radius / 512);

        for (int loopy = (gridPos.y - scope); loopy <= (gridPos.y + scope); ++loopy) {
            for (int loopx = (gridPos.x - scope); loopx <= (gridPos.x + scope); ++loopx) {
                if (loopy < 0) continue;
                if (loopy >= cells) continue;
                if (loopx < 0) continue;
                if (loopx >= cells) continue;


                // top tri
                // x, y
                VertexRenderList[0].vWorldPosition = _terrainVertices[6 * (loopx + (cells * loopy))].pos;
                // x + 1, y + 1
                VertexRenderList[1].vWorldPosition = _terrainVertices[6 * (loopx + (cells * loopy)) + 1].pos;
                // x + 1, y
                VertexRenderList[2].vWorldPosition = _terrainVertices[6 * (loopx + (cells * loopy)) + 2].pos;

                // bottom tri
                // x, y
                VertexRenderList[3].vWorldPosition = _terrainVertices[6 * (loopx + (cells * loopy)) + 3].pos;
                // x, y + 1
                VertexRenderList[4].vWorldPosition = _terrainVertices[6 * (loopx + (cells * loopy)) + 4].pos;
                // x + 1, y + 1
                VertexRenderList[5].vWorldPosition = _terrainVertices[6 * (loopx + (cells * loopy)) + 5].pos;

                float WorldMinZ = pOutdoor->GetPolygonMinZ(VertexRenderList, 6);
                float WorldMaxZ = pOutdoor->GetPolygonMaxZ(VertexRenderList, 6);

                // TODO(pskelton): terrain and boxes should be saved for easier retrieval
                // test expanded box against bloodsplat
                BBoxf thissquare{ _terrainVertices[6 * (loopx + (cells * loopy))].pos.x ,
                                  _terrainVertices[6 * (loopx + (cells * loopy)) + 1].pos.x,
                                  _terrainVertices[6 * (loopx + (cells * loopy)) + 1].pos.y,
                                  _terrainVertices[6 * (loopx + (cells * loopy))].pos.y,
                                  WorldMinZ,
                                  WorldMaxZ };

                // skip this square if no splat over lap
                if (!thissquare.intersectsCube(decal_builder->bloodsplat_container->pBloodsplats_to_apply[i].pos, decal_builder->bloodsplat_container->pBloodsplats_to_apply[i].radius))
                    continue;

                // splat hits this square of terrain
                bool fading = pOutdoor->pTerrain.isWaterOrShoreByGrid({loopx, loopy});

                const auto &[norm, norm2] = pOutdoor->pTerrain.normalsByGridUnsafe({loopx, loopy});

                float Light_tile_dist = 0.0;

                // top tri
                float _f1 = norm.x * pOutdoor->vSunlight.x + norm.y * pOutdoor->vSunlight.y + norm.z * pOutdoor->vSunlight.z;
                int dimming_level = std::clamp(static_cast<int>(20.0f - floorf(20.0f * _f1 + 0.5f)), 0, 31);

                decal_builder->ApplyBloodSplatToTerrain(fading, norm, &Light_tile_dist, VertexRenderList, i);
                Planef plane;
                plane.normal = norm;
                plane.dist = Light_tile_dist;
                if (decal_builder->uNumSplatsThisFace > 0)
                    decal_builder->BuildAndApplyDecals(31 - dimming_level, LocationTerrain, plane, 3, VertexRenderList, 0, -1);

                //bottom tri
                float _f = norm2.x * pOutdoor->vSunlight.x + norm2.y * pOutdoor->vSunlight.y + norm2.z * pOutdoor->vSunlight.z;
                dimming_level = std::clamp(static_cast<int>(20.0 - floorf(20.0 * _f + 0.5f)), 0, 31);

                decal_builder->ApplyBloodSplatToTerrain(fading, norm2, &Light_tile_dist, (VertexRenderList + 3), i);
                plane.normal = norm2;
                plane.dist = Light_tile_dist;
                if (decal_builder->uNumSplatsThisFace > 0)
                    decal_builder->BuildAndApplyDecals(31 - dimming_level, LocationTerrain, plane, 3, (VertexRenderList + 3), 0, -1);
            }
        }
    }

    // end of new system test
    return;

    // end shder version
}

void OpenGLRenderer::DrawOutdoorCanopy() {
    if (!pOutdoor)
        return;

    OutdoorVegetation &vegetation = pOutdoor->vegetation;
    if (!vegetation.hasCanopy())
        return;

    const float maxDistance = engine->config->graphics.VegetationDistance.value();
    if (maxDistance <= 0.0f)
        return;

    if (!_canopyBuffer || _canopyRevision != vegetation.canopyRevision()) {
        _canopyBuffer.reset(GL_STATIC_DRAW, &OutdoorVegetation::CanopyVertex::pos,
                            &OutdoorVegetation::CanopyVertex::texuv, &OutdoorVegetation::CanopyVertex::normal);
        _canopyBuffer.update(vegetation.canopyVertices());
        _canopyRevision = vegetation.canopyRevision();
    }

    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glFrontFace(GL_CCW);

    _set_3d_projection_matrix();
    _set_3d_modelview_matrix();

    const float fadeStart = maxDistance * (1.0f - OutdoorVegetation::fadeFraction);
    CanopyUniforms uniforms;
    uniforms.projection = projmat;
    uniforms.view = viewmat;
    uniforms.cameraPos = Vec3f(pCamera3D->vCameraPos.x, pCamera3D->vCameraPos.y, pCamera3D->vCameraPos.z);
    uniforms.fog = fog;
    uniforms.gamma = gamma;
    uniforms.sun = outdoorSunUniforms();
    uniforms.sun.specular = Colorf(0.0f, 0.0f, 0.0f);
    uniforms.fadeStart = fadeStart;
    uniforms.fadeEnd = maxDistance;
    uniforms.texture0 = 0;

    canopyshader.use();
    uniforms.submit(canopyshader);

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, vegetation.canopyTexture()->renderId().value());

    _canopyBuffer.bind();
    for (const OutdoorVegetation::CanopyBlock &block : vegetation.canopyBlocks()) {
        float dx = block.center.x - uniforms.cameraPos.x;
        float dy = block.center.y - uniforms.cameraPos.y;
        float horizontalDistance = std::sqrt(dx * dx + dy * dy);
        if (horizontalDistance + block.horizontalRadius < fadeStart)
            continue;
        if (!IsSphereInFrustum(block.center, block.radius))
            continue;
        glDrawArrays(GL_TRIANGLES, static_cast<GLint>(block.firstVertex), static_cast<GLsizei>(block.vertexCount));
        drawcalls++;
    }
    _canopyBuffer.unbind();

    glBindTexture(GL_TEXTURE_2D, 0);
    canopyshader.unuse();
}

// TODO(pskelton): renderbase
void OpenGLRenderer::DrawOutdoorSky() {
    double rot_to_rads = ((2 * M_PI) / 2048);

    // lowers clouds as party goes up
    float  horizon_height_offset = ((double)(pCamera3D->ViewPlaneDistPixels * pCamera3D->vCameraPos.z)
        / ((double)pCamera3D->ViewPlaneDistPixels + pCamera3D->GetFarClip())
        + (double)(pViewport.center().y));

    float depth_to_far_clip = std::cos((double)pCamera3D->_viewPitch * rot_to_rads) * pCamera3D->GetFarClip();
    float height_to_far_clip = std::sin((double)pCamera3D->_viewPitch * rot_to_rads) * pCamera3D->GetFarClip();

    float bot_y_proj = ((double)(pViewport.center().y) -
        (double)pCamera3D->ViewPlaneDistPixels /
        (depth_to_far_clip + 0.0000001) *
        (height_to_far_clip - (double)pCamera3D->vCameraPos.z));

    // if ( pParty->uCurrentHour > 20 || pParty->uCurrentHour < 5 )
    // pSkyPolygon.uTileBitmapID = pOutdoor->New_SKY_NIGHT_ID;
    // else
    // pSkyPolygon.uTileBitmapID = pOutdoor->sSky_TextureID; //179(original 166)
    // pSkyPolygon.pTexture = (Texture_MM7 *)(pSkyPolygon.uTileBitmapID != -1 ?
    // (int)&pBitmaps_LOD->pTextures[pSkyPolygon.uTileBitmapID] : 0);

    if (!pOutdoor->sky_texture)
        pOutdoor->sky_texture = assets->getBitmap("plansky3"); // TODO(pskelton): do we need this?

    if (pOutdoor->sky_texture) {
        int dimming_level = (uCurrentlyLoadedLevelType == LEVEL_OUTDOOR)? 31 : 0;
        int uNumVertices = 4;

        // plane of sky polygon rotation vector - pitch rotation around y
        float v18x = -std::sin((-pCamera3D->_viewPitch + 16) * rot_to_rads);
        float v18y = 0;
        float v18z = -std::cos((pCamera3D->_viewPitch + 16) * rot_to_rads);

        // Sky position on screen.
        //                X
        // 0._____________________________.3
        //  |8,8                    468,8 |
        //  |                             |
        //  |                             |
        // Y|                             |
        //  |                             |
        //  |8,351                468,351 |
        // 1._____________________________.2
        //
        VertexRenderList[0].vWorldViewProj.x = (double)pViewport.x;
        VertexRenderList[0].vWorldViewProj.y = (double)pViewport.y;

        VertexRenderList[1].vWorldViewProj.x = (double)pViewport.x;
        VertexRenderList[1].vWorldViewProj.y = (double)bot_y_proj + 1;

        VertexRenderList[2].vWorldViewProj.x = (double)(pViewport.x + pViewport.w - 1);
        VertexRenderList[2].vWorldViewProj.y = (double)bot_y_proj + 1;

        VertexRenderList[3].vWorldViewProj.x = (double)(pViewport.x + pViewport.w - 1);
        VertexRenderList[3].vWorldViewProj.y = (double)pViewport.y;

        float widthperpixel = 1 / pCamera3D->ViewPlaneDistPixels;

        for (unsigned i = 0; i < uNumVertices; ++i) {
            // outbound screen X dist
            float x_dist = widthperpixel * (pViewport.center().x - VertexRenderList[i].vWorldViewProj.x);
            // outbound screen y dist
            float y_dist = widthperpixel * (horizon_height_offset - VertexRenderList[i].vWorldViewProj.y);

            // rotate vectors to cam facing
            float skyfinalleft = (SkyBillboard.CamVecLeft_X * x_dist) + (SkyBillboard.CamVecLeft_Z * y_dist) + SkyBillboard.CamVecLeft_Y;
            float skyfinalfront = (SkyBillboard.CamVecFront_X * x_dist) + (SkyBillboard.CamVecFront_Z * y_dist) + SkyBillboard.CamVecFront_Y;

            // pitch rotate sky to get top
            float top_y_proj = v18x + v18y + v18z * y_dist;
            if (top_y_proj > 0.0f) top_y_proj = -0.0000001f;

            float worldviewdepth = -64.0 / top_y_proj;
            if (worldviewdepth < 0) worldviewdepth = pCamera3D->GetFarClip();

            // offset tex coords
            float texoffset_U = animTimer->time().realtimeSecondsFloat() + ((skyfinalleft * worldviewdepth));
            VertexRenderList[i].u = texoffset_U / ((float) pOutdoor->sky_texture->width());
            float texoffset_V = animTimer->time().realtimeSecondsFloat() + ((skyfinalfront * worldviewdepth));
            VertexRenderList[i].v = texoffset_V / ((float) pOutdoor->sky_texture->height());

            VertexRenderList[i].vWorldViewPosition.x = pCamera3D->GetFarClip();

            // this basically acts as texture perspective correction
            VertexRenderList[i]._rhw = (double)(worldviewdepth);
        }

        if (config->graphics.Fog.value()) {
            // fade sky
            VertexRenderList[4].vWorldViewProj.x = (double)pViewport.x;
            VertexRenderList[4].vWorldViewProj.y = (double)pViewport.y;
            VertexRenderList[5].vWorldViewProj.x = (double)pViewport.x;
            VertexRenderList[5].vWorldViewProj.y = (double)bot_y_proj - config->graphics.FogHorizon.value();
            VertexRenderList[6].vWorldViewProj.x = (double)(pViewport.x + pViewport.w - 1);
            VertexRenderList[6].vWorldViewProj.y = (double)bot_y_proj - config->graphics.FogHorizon.value();
            VertexRenderList[7].vWorldViewProj.x = (double)(pViewport.x + pViewport.w - 1);
            VertexRenderList[7].vWorldViewProj.y = (double)pViewport.y;

            // sub sky
            VertexRenderList[8].vWorldViewProj.x = (double)pViewport.x;
            VertexRenderList[8].vWorldViewProj.y = (double)bot_y_proj - config->graphics.FogHorizon.value();
            VertexRenderList[9].vWorldViewProj.x = (double)pViewport.x;
            VertexRenderList[9].vWorldViewProj.y = (double)(pViewport.y + pViewport.h - 1) + 1;
            VertexRenderList[10].vWorldViewProj.x = (double)(pViewport.x + pViewport.w - 1);
            VertexRenderList[10].vWorldViewProj.y = (double)(pViewport.y + pViewport.h - 1) + 1;
            VertexRenderList[11].vWorldViewProj.x = (double)(pViewport.x + pViewport.w - 1);
            VertexRenderList[11].vWorldViewProj.y = (double)bot_y_proj - config->graphics.FogHorizon.value();
        }

        _set_ortho_projection(1);
        _set_ortho_modelview();
        DrawOutdoorSkyPolygon(uNumVertices, pOutdoor->sky_texture, dimming_level);
    }
}



//----- (004A2DA3) --------------------------------------------------------
void OpenGLRenderer::DrawOutdoorSkyPolygon(int numVertices, Ptr<GraphicsImage> texture, int dimmingLevel) {
    auto texid = texture->renderId().value();

    float texidsolid = static_cast<float>(solidFillTexture()->renderId().value());

    //glBindTexture(GL_TEXTURE_2D, texture->GetOpenGlTexture());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);

    Colorf uTint = GetActorTintColor(dimmingLevel, 0, VertexRenderList[0].vWorldViewPosition.x, 1, 0).toColorf();
    Colorf uFogTint = GetLevelFogColor() == Color() ? outdoorAirFogTint(uTint) : uTint;
    float scrspace = pCamera3D->GetFarClip();

    // load up poly
    for (int z = 0; z < (numVertices - 2); z++) {
        // 123, 134, 145, 156..
        // copy first
        ForcePerVertex &v0 = _forcePerVertices.emplace_back();
        v0.pos = Vec3f(VertexRenderList[0].vWorldViewProj.x, VertexRenderList[0].vWorldViewProj.y, 1.0f);
        v0.w = VertexRenderList[0]._rhw;
        v0.texuv = Vec2f(VertexRenderList[0].u, VertexRenderList[0].v);
        v0.texw = 1.0f;
        v0.screenspace = scrspace;
        v0.color = uTint;
        v0.texid = texid;

        // copy other two (z+1)(z+2)
        for (unsigned i = 1; i < 3; ++i) {
            ForcePerVertex &v = _forcePerVertices.emplace_back();
            v.pos = Vec3f(VertexRenderList[z + i].vWorldViewProj.x, VertexRenderList[z + i].vWorldViewProj.y, 1.0f);
            v.w = VertexRenderList[z + i]._rhw;
            v.texuv = Vec2f(VertexRenderList[z + i].u, VertexRenderList[z + i].v);
            v.texw = 1.0f;
            v.screenspace = scrspace;
            v.color = uTint;
            v.texid = texid;
        }
    }

    if (config->graphics.Fog.value()) {
        // draw blend sky
        // load up poly
        for (int z = 4; z < 6; z++) {
            // 456, 467..
            // copy first
            ForcePerVertex &v0 = _forcePerVertices.emplace_back();
            v0.pos = Vec3f(VertexRenderList[4].vWorldViewProj.x, VertexRenderList[4].vWorldViewProj.y, 1.0f);
            v0.w = 1.0f;
            v0.texuv = Vec2f(0.5f, 0.5f);
            v0.texw = 1.0f;
            v0.screenspace = scrspace;
            v0.color = uFogTint;
            v0.color.a = 0;
            v0.texid = texidsolid;

            // copy other two (z+1)(z+2)
            for (unsigned i = 1; i < 3; ++i) {
                ForcePerVertex &v = _forcePerVertices.emplace_back();
                v.pos = Vec3f(VertexRenderList[z + i].vWorldViewProj.x, VertexRenderList[z + i].vWorldViewProj.y, 1.0f);
                v.w = 1.0f;
                v.texuv = Vec2f(0.5f, 0.5f);
                v.texw = 1.0f;
                v.screenspace = scrspace;
                v.color = uFogTint;
                v.color.a = ((z + i) == 7) ? 0.0f : 1.0f;
                v.texid = texidsolid;
            }
        }

        // draw sub sky
        // load up poly
        for (int z = 8; z < 10; z++) {
            // 456, 467..
            // copy first
            ForcePerVertex &v0 = _forcePerVertices.emplace_back();
            v0.pos = Vec3f(VertexRenderList[8].vWorldViewProj.x, VertexRenderList[8].vWorldViewProj.y, 1.0f);
            v0.w = 1.0f;
            v0.texuv = Vec2f(0.5f, 0.5f);
            v0.texw = 1.0f;
            v0.screenspace = scrspace;
            v0.color = uFogTint;
            v0.texid = texidsolid;

            // copy other two (z+1)(z+2)
            for (unsigned i = 1; i < 3; ++i) {
                ForcePerVertex &v = _forcePerVertices.emplace_back();
                v.pos = Vec3f(VertexRenderList[z + i].vWorldViewProj.x, VertexRenderList[z + i].vWorldViewProj.y, 1.0f);
                v.w = 1.0f;
                v.texuv = Vec2f(0.5f, 0.5f);
                v.texw = 1.0f;
                v.screenspace = scrspace;
                v.color = uFogTint;
                v.texid = texidsolid;
            }
        }
    }

    DrawForcePerVerts();
}

void OpenGLRenderer::DrawForcePerVerts() {
    if (_forcePerVertices.empty()) return;

    if (!_forcePerBuffer) {
        _forcePerBuffer.reset(GL_DYNAMIC_DRAW,
            &ForcePerVertex::pos,
            &ForcePerVertex::w,
            &ForcePerVertex::texuv,
            &ForcePerVertex::texw,
            &ForcePerVertex::screenspace,
            &ForcePerVertex::color);
    }

    _forcePerBuffer.update(_forcePerVertices);
    _forcePerBuffer.bind();

    forcepershader.use();

    // set fog - force perspective is handled slightly differently because of the sky
    ForcePerUniforms uniforms;
    uniforms.projection = projmat;
    uniforms.view = viewmat;

    if (config->graphics.Fog.value() && uCurrentlyLoadedLevelType == LEVEL_OUTDOOR) {
        Color fpfogcol = GetLevelFogColor();
        if (fpfogcol != Color()) {
            // Foggy weather.
            uniforms.fog.weakDensity = 0.25;
            uniforms.fog.strongDensity = 0.85;
            uniforms.fog.weakDistance = fog.weakDistance;
            uniforms.fog.strongDistance = fog.strongDistance;
            uniforms.fog.clipDistance = fog.clipDistance;
            uniforms.fog.color = Colorf(fpfogcol.r / 255.0f, fpfogcol.g / 255.0f, fpfogcol.b / 255.0f);
        } else {
            // Normal weather.
            uniforms.fog.weakDensity = 0.0f;
            uniforms.fog.strongDensity = 0.0f;
            uniforms.fog.weakDistance = pCamera3D->GetFarClip();
            uniforms.fog.strongDistance = pCamera3D->GetFarClip();
            uniforms.fog.clipDistance = pCamera3D->GetFarClip();
            Colorf uTint = GetActorTintColor(31, 0, pCamera3D->GetFarClip(), 1, 0).toColorf();
            uniforms.fog.color = outdoorAirFogTint(uTint);
        }
    } else {
        uniforms.fog.weakDensity = 0.0f;
        uniforms.fog.strongDensity = 0.0f;
        uniforms.fog.weakDistance = pCamera3D->GetFarClip();
        uniforms.fog.strongDistance = pCamera3D->GetFarClip();
        uniforms.fog.clipDistance = pCamera3D->GetFarClip();
        uniforms.fog.color = Colorf();
    }

    uniforms.submit(forcepershader);

    // draw all similar textures in batches
    size_t offset = 0;
    while (offset < _forcePerVertices.size()) {
        // set texture
        GLfloat thistex = _forcePerVertices[offset].texid;
        glBindTexture(GL_TEXTURE_2D, thistex);

        size_t cnt = 0;
        do {
            cnt++;
            if (offset + (3 * cnt) >= _forcePerVertices.size())
                break;
        } while (_forcePerVertices[offset + (cnt * 3)].texid == thistex);

        glDrawArrays(GL_TRIANGLES, offset, (3 * cnt));
        drawcalls++;

        offset += (3 * cnt);
    }

    forcepershader.unuse();
    _forcePerBuffer.unbind();

    _forcePerVertices.clear();
}

// TODO(pskelton): move ?
void OpenGLRenderer::SetFogParametersGL() {
    if (config->graphics.Fog.value() && uCurrentlyLoadedLevelType == LEVEL_OUTDOOR) {
        Color fogcol = GetLevelFogColor();

        if (fogcol != Color()) {
            fog.weakDensity = 0.25;
            fog.strongDensity = 0.85;
            fog.weakDistance = pOutdoor->weather.fogWeakDistance;
            fog.strongDistance = pOutdoor->weather.fogStrongDistance;
            fog.clipDistance = pCamera3D->GetFarClip();
            fog.color = fogcol.toColorf();
        } else {
            fog.weakDensity = 0;
            fog.strongDensity = 0;
            fog.weakDistance = pCamera3D->GetFarClip() * config->graphics.FogDepthRatio.value();
            fog.strongDistance = pCamera3D->GetFarClip() * (1 + config->graphics.FogDepthRatio.value()) / 2;
            fog.clipDistance = pCamera3D->GetFarClip();

            // grabs sky back fog colour
            Color uTint = GetActorTintColor(31, 0, fog.clipDistance, 1, 0);
            fog.color = outdoorAirFogTint(uTint.toColorf());
        }
    } else {
        // puts fog beyond viewclip so we never see it
        fog.weakDensity = 0;
        fog.strongDensity = 0;
        fog.weakDistance = pCamera3D->GetFarClip();
        fog.strongDistance = pCamera3D->GetFarClip();
        fog.clipDistance = pCamera3D->GetFarClip();
    }
}

static void appendBillboardVertices(std::vector<BillboardVertex> &vertices, const RenderBillboardD3D &billboard,
                                    float texid, float oneon, float oneof) {
    float oneoz = 1.0f / billboard.view_space_z;
    float depth = (oneoz - oneon) / (oneof - oneon);
    float blend = static_cast<float>(billboard.opacity);

    const Rectf textureRect = billboard.textureRect;
    auto texcoord = [&textureRect](const Vec2f &point) {
        return Vec2f(textureRect.x + std::clamp(point.x, 0.01f, 0.99f) * textureRect.w,
                     textureRect.y + std::clamp(point.y, 0.01f, 0.99f) * textureRect.h);
    };

    auto append = [&](const RenderVertexD3D3 &quad) {
        BillboardVertex &vertex = vertices.emplace_back();
        vertex.pos = Vec3f(quad.pos.x, quad.pos.y, depth);
        vertex.texuv = texcoord(quad.texcoord);
        vertex.color = quad.diffuse.toColorf();
        vertex.screenspace = billboard.view_space_L2;
        vertex.texid = texid;
        vertex.blend = blend;
        vertex.paletteId = billboard.paletteId;
    };

    append(billboard.pQuads[0]);
    append(billboard.pQuads[1]);
    append(billboard.pQuads[2]);
    if (billboard.pQuads[3].pos.x != 0.0f && billboard.pQuads[3].pos.y != 0.0f && billboard.pQuads[3].pos.z != 0.0f) {
        append(billboard.pQuads[0]);
        append(billboard.pQuads[2]);
        append(billboard.pQuads[3]);
    }
}

//----- (004A1C1E) --------------------------------------------------------
void OpenGLRenderer::DoRenderBillboards_D3D() {
    BaseRenderer::DoRenderBillboards_D3D();

    glEnable(GL_BLEND);
    glDepthMask(GL_FALSE); // in theory billboards all sorted by depth so dont cull by depth test
    glDisable(GL_CULL_FACE); // some quads are reversed to reuse sprites opposite hand

    _set_ortho_projection(1);
    _set_ortho_modelview();

    if (!_billboardVertices.empty())
        MM_TRACE("Billboard shader store isnt empty!");

    // track loaded tex
    float gltexid = 0;

    float oneon = 1.0f / (pCamera3D->GetNearClip() * 2.0f);
    float oneof = 1.0f / (pCamera3D->GetFarClip());

    for (int i = numBillboardsD3D - 1; i >= 0; --i) {
        RenderBillboardD3D* billboard = pSortedBillboardRenderListD3D[i];

        //int palette{ pBillboardRenderListD3D[i].PaletteID};

        if (billboard->texture) {
            auto texture = billboard->texture;
            gltexid = texture->renderId().value();
        } else {
            gltexid = static_cast<float>(spell_fx_renderer->effpar03->renderId().value());
        }

        //if (gltexid != testtexid) {
        //    gltexid = testtexid;
        //    glBindTexture(GL_TEXTURE_2D, gltexid);
        //}

        appendBillboardVertices(_billboardVertices, *billboard, gltexid, oneon, oneof);
    }

    DrawBillboards();

    //glDisable(GL_BLEND);
    glDepthMask(GL_TRUE);
}

void OpenGLRenderer::SetVegetationRegion(size_t index, std::span<const VegetationInstance> instances) {
    if (index >= _vegetationRegions.size())
        _vegetationRegions.resize(index + 1);

    VegetationRegionBuffer &region = _vegetationRegions[index];
    if (region.vao != 0) {
        glDeleteVertexArrays(1, &region.vao);
        region.vao = 0;
    }
    if (region.vbo != 0) {
        glDeleteBuffers(1, &region.vbo);
        region.vbo = 0;
    }
    region.instanceCount = 0;

    if (instances.empty())
        return;

    if (_vegetationQuadBuffer == 0) {
        static constexpr std::array<Vec2f, 6> corners = {{
            Vec2f(0.0f, 0.0f), Vec2f(0.0f, 1.0f), Vec2f(1.0f, 1.0f),
            Vec2f(0.0f, 0.0f), Vec2f(1.0f, 1.0f), Vec2f(1.0f, 0.0f)
        }};
        glGenBuffers(1, &_vegetationQuadBuffer);
        glBindBuffer(GL_ARRAY_BUFFER, _vegetationQuadBuffer);
        glBufferData(GL_ARRAY_BUFFER, sizeof(corners), corners.data(), GL_STATIC_DRAW);
        glBindBuffer(GL_ARRAY_BUFFER, 0);
    }

    glGenVertexArrays(1, &region.vao);
    glGenBuffers(1, &region.vbo);
    glBindVertexArray(region.vao);

    glBindBuffer(GL_ARRAY_BUFFER, _vegetationQuadBuffer);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(Vec2f), nullptr);

    glBindBuffer(GL_ARRAY_BUFFER, region.vbo);
    glBufferData(GL_ARRAY_BUFFER, instances.size() * sizeof(VegetationInstance), instances.data(), GL_STATIC_DRAW);

    auto setInstanceAttribute = [&](GLuint location, GLint size, size_t offset) {
        glEnableVertexAttribArray(location);
        glVertexAttribPointer(location, size, GL_FLOAT, GL_FALSE, sizeof(VegetationInstance),
                              reinterpret_cast<const void *>(offset));
        glVertexAttribDivisor(location, 1);
    };
    setInstanceAttribute(1, 3, offsetof(VegetationInstance, pos));
    setInstanceAttribute(2, 1, offsetof(VegetationInstance, halfWidth));
    setInstanceAttribute(3, 1, offsetof(VegetationInstance, height));
    setInstanceAttribute(4, 1, offsetof(VegetationInstance, scale));
    setInstanceAttribute(5, 2, offsetof(VegetationInstance, atlasOrigin));
    setInstanceAttribute(6, 2, offsetof(VegetationInstance, atlasSize));
    setInstanceAttribute(7, 1, offsetof(VegetationInstance, paletteId));

    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    region.instanceCount = static_cast<GLsizei>(instances.size());
}

void OpenGLRenderer::ClearVegetationRegions() {
    releaseVegetationRegions();
}

void OpenGLRenderer::releaseVegetationRegions() {
    for (VegetationRegionBuffer &region : _vegetationRegions) {
        if (region.vao != 0)
            glDeleteVertexArrays(1, &region.vao);
        if (region.vbo != 0)
            glDeleteBuffers(1, &region.vbo);
    }
    _vegetationRegions.clear();
    if (_vegetationQuadBuffer != 0) {
        glDeleteBuffers(1, &_vegetationQuadBuffer);
        _vegetationQuadBuffer = 0;
    }
    if (_vegetationLightsTexture != 0) {
        glDeleteTextures(1, &_vegetationLightsTexture);
        _vegetationLightsTexture = 0;
    }
}

void OpenGLRenderer::DrawVegetation(std::span<const VegetationRegionDraw> regions, Ptr<GraphicsImage> atlas) {
    if (regions.empty() || !atlas || _vegetationRegions.empty())
        return;

    const float maxDistance = engine->config->graphics.VegetationDistance.value();

    std::array<float, VEGETATION_LIGHT_TEXTURE_WIDTH * VEGETATION_LIGHT_TEXTURE_HEIGHT * 4> lightData{};
    int lightCount = 0;
    auto addLight = [&](const Vec3f &pos, int radius) {
        if (lightCount >= VEGETATION_MAX_LIGHTS)
            return;
        float *entry = lightData.data() + lightCount * 4;
        entry[0] = pos.x;
        entry[1] = pos.y;
        entry[2] = pos.z;
        entry[3] = static_cast<float>(radius);
        lightCount++;
    };
    if (pMobileLightsStack) {
        for (unsigned i = 0; i < pMobileLightsStack->uNumLightsActive; i++)
            addLight(pMobileLightsStack->pLights[i].vPosition, pMobileLightsStack->pLights[i].uRadius);
    }
    if (pStationaryLightsStack) {
        for (unsigned i = 0; i < pStationaryLightsStack->uNumLightsActive; i++)
            addLight(pStationaryLightsStack->pLights[i].vPosition, pStationaryLightsStack->pLights[i].uRadius);
    }

    glActiveTexture(GL_TEXTURE0 + VEGETATION_LIGHT_TEXTURE_UNIT);
    if (_vegetationLightsTexture == 0) {
        glGenTextures(1, &_vegetationLightsTexture);
        glBindTexture(GL_TEXTURE_2D, _vegetationLightsTexture);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, VEGETATION_LIGHT_TEXTURE_WIDTH, VEGETATION_LIGHT_TEXTURE_HEIGHT,
                     0, GL_RGBA, GL_FLOAT, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    }
    glBindTexture(GL_TEXTURE_2D, _vegetationLightsTexture);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, VEGETATION_LIGHT_TEXTURE_WIDTH, VEGETATION_LIGHT_TEXTURE_HEIGHT,
                    GL_RGBA, GL_FLOAT, lightData.data());

    _set_ortho_projection(1);
    _set_ortho_modelview();

    ensurePaletteTexture();

    vegetationshader.use();

    glActiveTexture(GL_TEXTURE0 + PALETTE_TEXTURE_UNIT);
    glBindTexture(GL_TEXTURE_2D, paltex2D);
    glActiveTexture(GL_TEXTURE0);

    VegetationUniforms uniforms;
    uniforms.projection = projmat;
    uniforms.view = viewmat;
    uniforms.cameraRotation = pCamera3D->ViewMatrix;
    uniforms.cameraPos = Vec3f(pCamera3D->vCameraPos.x, pCamera3D->vCameraPos.y, pCamera3D->vCameraPos.z);
    uniforms.viewportCenter = Vec2f(pViewport.center().x, pViewport.center().y);
    uniforms.viewPlaneDist = pCamera3D->ViewPlaneDistPixels;
    uniforms.nearClip = pCamera3D->GetNearClip();
    uniforms.farClip = pCamera3D->GetFarClip();
    uniforms.maxDistance = maxDistance;
    uniforms.fadeStart = maxDistance * (1.0f - OutdoorVegetation::fadeFraction);
    uniforms.fog = fog;
    uniforms.gamma = gamma;
    uniforms.paltex2D = PALETTE_TEXTURE_UNIT;
    uniforms.texture0 = 0;
    uniforms.lightData = VEGETATION_LIGHT_TEXTURE_UNIT;
    uniforms.tintArmageddon = pParty->armageddon_timer ? 1 : 0;
    bool isNight = pWeather->bNight;
    if (engine->IsUnderwater())
        isNight = false;
    uniforms.tintNight = isNight ? 1 : 0;
    uniforms.tintUnderwater = engine->IsUnderwater() ? 1 : 0;
    uniforms.fogDensity = pOutdoor->fFogDensity;
    uniforms.maxTerrainDimming = pOutdoor->max_terrain_dimming_level;
    uniforms.underwaterColor = Vec3f(colorTable.Topaz.r, colorTable.Topaz.g, colorTable.Topaz.b);
    uniforms.lightCount = lightCount;
    uniforms.submit(vegetationshader);

    glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(atlas->renderId().value()));
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDisable(GL_CULL_FACE);
    glEnable(GL_DEPTH_TEST);
    // Equal depths keep the sprite drawn first, so the nearest plant wins.
    glDepthFunc(GL_LESS);
    glDepthMask(GL_TRUE);

    for (const VegetationRegionDraw &entry : regions) {
        if (entry.region >= _vegetationRegions.size())
            continue;
        const VegetationRegionBuffer &region = _vegetationRegions[entry.region];
        if (region.vao == 0 || region.instanceCount == 0 || entry.instanceCount == 0)
            continue;
        GLsizei count = static_cast<GLsizei>(
            std::min(entry.instanceCount, static_cast<size_t>(region.instanceCount)));
        glBindVertexArray(region.vao);
        glDrawArraysInstanced(GL_TRIANGLES, 0, 6, count);
        drawcalls++;
    }

    glBindVertexArray(0);
    vegetationshader.unuse();

    glDepthFunc(GL_LEQUAL);
}

void OpenGLRenderer::ensurePaletteTexture() {
    if (paltex2D != 0)
        return;

    std::vector<Color> palettes;
    palettes.reserve(PALETTE_COUNT * 256);
    for (int paletteId = 0; paletteId < PALETTE_COUNT; paletteId++)
        std::ranges::copy(engine->resources()->palette(paletteId).colors, std::back_inserter(palettes));

    glActiveTexture(GL_TEXTURE0 + PALETTE_TEXTURE_UNIT);
    glGenTextures(1, &paltex2D);
    glBindTexture(GL_TEXTURE_2D, paltex2D);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 256, PALETTE_COUNT, 0, GL_RGBA, GL_UNSIGNED_BYTE, palettes.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
}

// name better
void OpenGLRenderer::DrawBillboards() {
    if (_billboardVertices.empty()) return;

    if (!_billboardBuffer) {
        _billboardBuffer.reset(GL_DYNAMIC_DRAW,
            &BillboardVertex::pos,
            &BillboardVertex::texuv,
            &BillboardVertex::color,
            &BillboardVertex::screenspace,
            &BillboardVertex::texid,
            &BillboardVertex::paletteId);
    }

    ensurePaletteTexture();

    _billboardBuffer.update(_billboardVertices);
    _billboardBuffer.bind();

    billbshader.use();

    // set sampler to palette
    glActiveTexture(GL_TEXTURE0 + PALETTE_TEXTURE_UNIT);
    glBindTexture(GL_TEXTURE_2D, paltex2D);

    glActiveTexture(GL_TEXTURE0);

    BillboardUniforms uniforms;
    uniforms.projection = projmat;
    uniforms.view = viewmat;
    uniforms.fog = fog;
    uniforms.gamma = gamma;
    uniforms.paltex2D = PALETTE_TEXTURE_UNIT;
    uniforms.submit(billbshader);

    int weakDistanceLocation = billbshader.uniformLocation("fog.weakDistance");
    int strongDistanceLocation = billbshader.uniformLocation("fog.strongDistance");

    size_t offset = 0;
    while (offset < _billboardVertices.size()) {
        // set texture
        GLfloat thistex = _billboardVertices[offset].texid;
        glBindTexture(GL_TEXTURE_2D, _billboardVertices[offset].texid);
        if (_billboardVertices[offset].paletteId) {
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        } else {
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        }

        GLfloat thisblend = _billboardVertices[offset].blend;
        if (thisblend == 0.0) {
            // disable alpha blending and enable fog for opaque items
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            glUniform1f(weakDistanceLocation, GLfloat(fog.weakDistance));
            glUniform1f(strongDistanceLocation, GLfloat(fog.strongDistance));
        } else {
            // enable blending and disable fog for transparent items
            glBlendFunc(GL_ONE, GL_ONE);
            glUniform1f(weakDistanceLocation, GLfloat(fog.clipDistance));
            glUniform1f(strongDistanceLocation, GLfloat(fog.clipDistance));
        }


        size_t cnt = 0;
        do {
            cnt++;
            if (offset + (3 * cnt) >= _billboardVertices.size())
                break;
        } while (_billboardVertices[offset + (cnt * 3)].texid == thistex && _billboardVertices[offset + (cnt * 3)].blend == thisblend);

        glDrawArrays(GL_TRIANGLES, offset, (3 * cnt));
        drawcalls++;

        offset += (3 * cnt);
    }

    billbshader.unuse();
    _billboardBuffer.unbind();
    _billboardVertices.clear();
}

void OpenGLRenderer::SetUIClipRect(const Recti &rect) {
    this->clipRect = rect;
    if (_sceneTargetActive) {
        Recti sceneRect = frameLayout.toScene(rect);
        glScissor(sceneRect.x, frameLayout.sceneSize.h - sceneRect.y - sceneRect.h, sceneRect.w, sceneRect.h);
    } else if (frameLayout.fullscreenHud) {
        const Recti &logical = frameLayout.logicalRect;
        glScissor(rect.x - logical.x, logical.y + logical.h - rect.y - rect.h, rect.w, rect.h);
    } else {
        glScissor(rect.x, outputRender.h - rect.y - rect.h, rect.w, rect.h); // invert glscissor co-ords 0,0 is BL
    }
}

void OpenGLRenderer::ResetUIClipRect() {
    this->SetUIClipRect(frameLayout.fullscreenHud ? frameLayout.logicalRect : Recti(Pointi(0, 0), outputRender));
}

void OpenGLRenderer::BeginScene2D() {
    // Setup for 2D

    if (outputRender != outputPresent || frameLayout.isLayered()) {
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, framebuffer);

        glFramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, framebufferTextures[0], 0);
        glFramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, framebufferTextures[1], 0);

        GL_Check_Framebuffer(__FUNCTION__);
    }

    _sceneTargetActive = false;
    if (frameLayout.isLayered())
        SetUIClipRect(clipRect);

    glDepthMask(GL_FALSE);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);

    _set_ortho_projection();
    _set_ortho_modelview();
}

void OpenGLRenderer::DrawQuad2D(Ptr<GraphicsImage> texture, const Recti &srcRect, const Recti &dstRect, Color color) {
    assert(texture);

    if (engine->callObserver)
        engine->callObserver->notify(CALL_DRAW_2D_TEXTURE, texture->name());

    // Early out if destination is completely outside render area.
    if (!frameLayout.fullscreenHud && (dstRect.x >= outputRender.w || dstRect.y >= outputRender.h))
        return;

    // Clip destination rect against clip rect.
    Recti clippedDst = dstRect & this->clipRect;
    if (clippedDst.isEmpty())
        return;

    // Calculate how much was clipped from each side as a fraction of original size.
    float leftClip = (clippedDst.x - dstRect.x) / float(dstRect.w);
    float topClip = (clippedDst.y - dstRect.y) / float(dstRect.h);
    float rightClip = (clippedDst.x + clippedDst.w - dstRect.x) / float(dstRect.w);
    float bottomClip = (clippedDst.y + clippedDst.h - dstRect.y) / float(dstRect.h);

    // Convert srcRect to UV coordinates and apply proportional clipping.
    float texWidth = texture->width();
    float texHeight = texture->height();
    float srcU1 = srcRect.x / texWidth;
    float srcV1 = srcRect.y / texHeight;
    float srcU2 = (srcRect.x + srcRect.w) / texWidth;
    float srcV2 = (srcRect.y + srcRect.h) / texHeight;

    // Interpolate UVs based on clipping.
    float u1 = srcU1 + (srcU2 - srcU1) * leftClip;
    float v1 = srcV1 + (srcV2 - srcV1) * topClip;
    float u2 = srcU1 + (srcU2 - srcU1) * rightClip;
    float v2 = srcV1 + (srcV2 - srcV1) * bottomClip;

    Colorf cf = color.toColorf();
    int gltexid = texture->renderId().value();

    float drawx = clippedDst.x;
    float drawy = clippedDst.y;
    float drawz = clippedDst.x + clippedDst.w;
    float draww = clippedDst.y + clippedDst.h;

    // Triangle 1: top-left, top-right, bottom-right
    TwoDVertex &vert0 = _twodVertices.emplace_back();
    vert0.pos = Vec3f(drawx, drawy, 0);
    vert0.texuv = Vec2f(u1, v1);
    vert0.color = cf;
    vert0.texid = gltexid;
    vert0.paletteid = 0;

    TwoDVertex &vert1 = _twodVertices.emplace_back();
    vert1.pos = Vec3f(drawz, drawy, 0);
    vert1.texuv = Vec2f(u2, v1);
    vert1.color = cf;
    vert1.texid = gltexid;
    vert1.paletteid = 0;

    TwoDVertex &vert2 = _twodVertices.emplace_back();
    vert2.pos = Vec3f(drawz, draww, 0);
    vert2.texuv = Vec2f(u2, v2);
    vert2.color = cf;
    vert2.texid = gltexid;
    vert2.paletteid = 0;

    // Triangle 2: top-left, bottom-right, bottom-left
    TwoDVertex &vert3 = _twodVertices.emplace_back();
    vert3.pos = Vec3f(drawx, drawy, 0);
    vert3.texuv = Vec2f(u1, v1);
    vert3.color = cf;
    vert3.texid = gltexid;
    vert3.paletteid = 0;

    TwoDVertex &vert4 = _twodVertices.emplace_back();
    vert4.pos = Vec3f(drawz, draww, 0);
    vert4.texuv = Vec2f(u2, v2);
    vert4.color = cf;
    vert4.texid = gltexid;
    vert4.paletteid = 0;

    TwoDVertex &vert5 = _twodVertices.emplace_back();
    vert5.pos = Vec3f(drawx, draww, 0);
    vert5.texuv = Vec2f(u1, v2);
    vert5.color = cf;
    vert5.texid = gltexid;
    vert5.paletteid = 0;
}

void OpenGLRenderer::BeginTextNew(Ptr<GraphicsImage> texture) {
    // draw any images in buffer
    if (!_twodVertices.empty())
        DrawTwodVerts();

    // if we are changing font draw whats in the text buffer
    if (texture->renderId().value() != _textTexture)
        EndTextNew();

    _textTexture = texture->renderId().value();
    _textAtlasSize = texture->size();
}

void OpenGLRenderer::EndTextNew() {
    if (_textVertices.empty()) return;

    if (!_twodVertices.empty())
        DrawTwodVerts();

    if (!_textBuffer) {
        _textBuffer.reset(GL_DYNAMIC_DRAW,
            &TextVertex::pos,
            &TextVertex::texuv,
            arrayElement(&TextVertex::colors, 0),
            arrayElement(&TextVertex::colors, 1),
            arrayElement(&TextVertex::colors, 2),
            arrayElement(&TextVertex::colors, 3));
    }

    _textBuffer.update(_textVertices);
    _textBuffer.bind();

    textshader.use();

    glEnable(GL_BLEND);
    if (frameLayout.isLayered())
        glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    else
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    TextUniforms uniforms;
    uniforms.projection = projmat;
    uniforms.view = viewmat;
    uniforms.submit(textshader);

    // set texture
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, _textTexture);

    glDrawArrays(GL_TRIANGLES, 0, _textVertices.size());
    drawcalls++;

    textshader.unuse();
    _textBuffer.unbind();

    glBindTexture(GL_TEXTURE_2D, 0);

    _textVertices.clear();
}

void OpenGLRenderer::DrawTextNew(const Recti &srcRect, const Recti &dstRect, const TextColors &colors) {
    std::array<Colorf, 4> cf;
    for (size_t i = 0; i < cf.size(); i++) {
        cf[i] = colors[i].toColorf();
        // not 100% sure why this is required but it is
        if (cf[i].r == 0.0f)
            cf[i].r = 0.00392f;
    }

    // check bounds
    if (!frameLayout.fullscreenHud && (dstRect.x >= outputRender.w || dstRect.y >= outputRender.h))
        return;

    // check for overlap
    if (!dstRect.intersects(this->clipRect))
        return;

    float drawx = static_cast<float>(dstRect.x);
    float drawy = static_cast<float>(dstRect.y);
    float drawz = static_cast<float>(dstRect.x + dstRect.w);
    float draww = static_cast<float>(dstRect.y + dstRect.h);

    float texx = static_cast<float>(srcRect.x) / _textAtlasSize.w;
    float texy = static_cast<float>(srcRect.y) / _textAtlasSize.h;
    float texz = static_cast<float>(srcRect.x + srcRect.w) / _textAtlasSize.w;
    float texw = static_cast<float>(srcRect.y + srcRect.h) / _textAtlasSize.h;

    // Triangle 1: top-left, top-right, bottom-right
    TextVertex &vert0 = _textVertices.emplace_back();
    vert0.pos = Vec3f(drawx, drawy, 0);
    vert0.texuv = Vec2f(texx, texy);
    vert0.colors = cf;

    TextVertex &vert1 = _textVertices.emplace_back();
    vert1.pos = Vec3f(drawz, drawy, 0);
    vert1.texuv = Vec2f(texz, texy);
    vert1.colors = cf;

    TextVertex &vert2 = _textVertices.emplace_back();
    vert2.pos = Vec3f(drawz, draww, 0);
    vert2.texuv = Vec2f(texz, texw);
    vert2.colors = cf;

    // Triangle 2: top-left, bottom-right, bottom-left
    TextVertex &vert3 = _textVertices.emplace_back();
    vert3.pos = Vec3f(drawx, drawy, 0);
    vert3.texuv = Vec2f(texx, texy);
    vert3.colors = cf;

    TextVertex &vert4 = _textVertices.emplace_back();
    vert4.pos = Vec3f(drawz, draww, 0);
    vert4.texuv = Vec2f(texz, texw);
    vert4.colors = cf;

    TextVertex &vert5 = _textVertices.emplace_back();
    vert5.pos = Vec3f(drawx, draww, 0);
    vert5.texuv = Vec2f(texx, texw);
    vert5.colors = cf;
}

Sizei OpenGLRenderer::interfaceLayerSize() const {
    return frameLayout.fullscreenHud ? frameLayout.logicalRect.size() : outputRender;
}

Rectf OpenGLRenderer::classicInterfaceSource() const {
    if (!frameLayout.fullscreenHud)
        return Rectf(0.0f, 0.0f, outputRender.w, outputRender.h);

    return Rectf(-frameLayout.logicalRect.x, -frameLayout.logicalRect.y, outputRender.w, outputRender.h);
}

Rectf OpenGLRenderer::fullscreenInterfaceSource() const {
    Sizei size = interfaceLayerSize();
    if (!frameLayout.fullscreenHud)
        return Rectf(0.0f, 0.0f, size.w, size.h);

    const FrameLayout &layout = frameLayout;
    float u0 = -static_cast<float>(layout.presentRect.x) / layout.scale - layout.logicalRect.x;
    float v0 = static_cast<float>(layout.logicalRect.y + layout.logicalRect.h) -
               static_cast<float>(outputPresent.h - layout.presentRect.y) / layout.scale;
    float u1 = u0 + outputPresent.w / layout.scale;
    float v1 = v0 + outputPresent.h / layout.scale;
    u0 = std::clamp(u0, 0.0f, static_cast<float>(size.w));
    v0 = std::clamp(v0, 0.0f, static_cast<float>(size.h));
    u1 = std::clamp(u1, 0.0f, static_cast<float>(size.w));
    v1 = std::clamp(v1, 0.0f, static_cast<float>(size.h));
    return Rectf(u0, v0, std::max(0.0f, u1 - u0), std::max(0.0f, v1 - v0));
}

void OpenGLRenderer::drawInterfaceLayer(const Recti &targetRect) {
    Sizei size = interfaceLayerSize();
    drawTextureLayer(framebufferTextures[0], size, Rectf(0.0f, 0.0f, size.w, size.h), targetRect);
}

void OpenGLRenderer::drawTextureLayer(GLuint texture, Sizei textureSize, const Rectf &srcRect, const Recti &targetRect) {
    if (!_twodBuffer) {
        _twodBuffer.reset(GL_DYNAMIC_DRAW,
            &TwoDVertex::pos,
            &TwoDVertex::texuv,
            &TwoDVertex::color,
            &TwoDVertex::texid,
            &TwoDVertex::paletteid);
    }

    ensurePaletteTexture();

    float w = static_cast<float>(targetRect.w);
    float h = static_cast<float>(targetRect.h);
    float textureId = static_cast<float>(texture);
    float u1 = srcRect.x / textureSize.w;
    float v1 = srcRect.y / textureSize.h;
    float u2 = (srcRect.x + srcRect.w) / textureSize.w;
    float v2 = (srcRect.y + srcRect.h) / textureSize.h;

    std::array<TwoDVertex, 6> vertices = {};
    auto addVertex = [&](int index, float x, float y, float u, float v) {
        TwoDVertex &vertex = vertices[index];
        vertex.pos = Vec3f(x, y, 0);
        vertex.texuv = Vec2f(u, v);
        vertex.color = colorTable.White.toColorf();
        vertex.texid = textureId;
        vertex.paletteid = 0;
    };
    addVertex(0, 0, 0, u1, v1);
    addVertex(1, w, 0, u2, v1);
    addVertex(2, w, h, u2, v2);
    addVertex(3, 0, 0, u1, v1);
    addVertex(4, w, h, u2, v2);
    addVertex(5, 0, h, u1, v2);

    glViewport(targetRect.x, targetRect.y, targetRect.w, targetRect.h);

    _twodBuffer.update(vertices);
    _twodBuffer.bind();

    twodshader.use();

    glActiveTexture(GL_TEXTURE0 + PALETTE_TEXTURE_UNIT);
    glBindTexture(GL_TEXTURE_2D, paltex2D);
    glActiveTexture(GL_TEXTURE0);

    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);

    TwoDUniforms uniforms;
    uniforms.projection = glm::ortho(0.0f, w, 0.0f, h, -1.0f, 1.0f);
    uniforms.view = glm::mat4(1);
    uniforms.paltex2D = PALETTE_TEXTURE_UNIT;
    uniforms.texture0 = 0;
    uniforms.submit(twodshader);

    GLenum filter = config->graphics.RenderFilter.value() == 1 ? GL_LINEAR : GL_NEAREST;
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    glDrawArrays(GL_TRIANGLES, 0, vertices.size());
    drawcalls++;

    twodshader.unuse();
    _twodBuffer.unbind();
    glBindTexture(GL_TEXTURE_2D, 0);

    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
}

void OpenGLRenderer::drawDarkOverlay(float alpha) {
    ensurePaletteTexture();

    if (!_twodBuffer) {
        _twodBuffer.reset(GL_DYNAMIC_DRAW,
            &TwoDVertex::pos,
            &TwoDVertex::texuv,
            &TwoDVertex::color,
            &TwoDVertex::texid,
            &TwoDVertex::paletteid);
    }

    const float w = static_cast<float>(outputPresent.w);
    const float h = static_cast<float>(outputPresent.h);
    Colorf color = Color(0, 0, 0, static_cast<int>(std::lround(alpha * 255.0f))).toColorf();
    GLuint fillTexture = solidFillTexture()->renderId().value();
    float textureId = static_cast<float>(fillTexture);

    std::array<TwoDVertex, 6> vertices = {};
    const std::array<Pointf, 6> positions = {{{0.0f, 0.0f}, {w, 0.0f}, {w, h}, {0.0f, 0.0f}, {w, h}, {0.0f, h}}};
    for (int i = 0; i < 6; ++i) {
        vertices[i].pos = Vec3f(positions[i].x, positions[i].y, 0.0f);
        vertices[i].texuv = Vec2f(0.5f, 0.5f);
        vertices[i].color = color;
        vertices[i].texid = textureId;
        vertices[i].paletteid = 0;
    }

    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glViewport(0, 0, outputPresent.w, outputPresent.h);

    _twodBuffer.update(vertices);
    _twodBuffer.bind();

    twodshader.use();

    glActiveTexture(GL_TEXTURE0 + PALETTE_TEXTURE_UNIT);
    glBindTexture(GL_TEXTURE_2D, paltex2D);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, fillTexture);

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    TwoDUniforms uniforms;
    uniforms.projection = glm::ortho(0.0f, w, h, 0.0f, -1.0f, 1.0f);
    uniforms.view = glm::mat4(1);
    uniforms.paltex2D = PALETTE_TEXTURE_UNIT;
    uniforms.texture0 = 0;
    uniforms.submit(twodshader);

    glDrawArrays(GL_TRIANGLES, 0, vertices.size());
    drawcalls++;

    twodshader.unuse();
    _twodBuffer.unbind();
    glBindTexture(GL_TEXTURE_2D, 0);

    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
}

void OpenGLRenderer::flushAndScale() {
    _lastFrameSceneBegun = _sceneBegunThisFrame;
    _lastFramePausedWorld = _pausedWorld;

    // flush any undrawn items
    DrawTwodVerts();
    EndLines2D();
    EndTextNew();

    if (frameLayout.isLayered()) {
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
        glDisable(GL_SCISSOR_TEST);

        glViewport(0, 0, outputPresent.w, outputPresent.h);
        glClearColor(0.0, 0.0, 0.0, 1.0);
        glClearDepthf(1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        if (frameLayout.fullscreenHud && !_sceneBegunThisFrame) {
            _sceneTargetActive = false;
            if (panelsTexture && _panelsLayerUsed)
                drawTextureLayer(panelsTexture, outputPresent, Rectf(0.0f, 0.0f, outputPresent.w, outputPresent.h), Recti(Pointi(0, 0), outputPresent));
            Sizei interfaceSize = interfaceLayerSize();
            drawTextureLayer(framebufferTextures[0], interfaceSize, classicInterfaceSource(), frameLayout.presentRect);
            _sceneBegunThisFrame = false;
            _pausedWorld = false;
            return;
        }

        glBindFramebuffer(GL_READ_FRAMEBUFFER, sceneFramebuffer);
        if (frameLayout.fullscreenHud) {
            glBlitFramebuffer(0, 0, frameLayout.sceneSize.w, frameLayout.sceneSize.h,
                              0, 0, outputPresent.w, outputPresent.h,
                              GL_COLOR_BUFFER_BIT, GL_NEAREST);
            glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);

            _sceneTargetActive = false;
            if (_pausedWorld)
                drawDarkOverlay(0.5f);
            if (panelsTexture && _panelsLayerUsed)
                drawTextureLayer(panelsTexture, outputPresent, Rectf(0.0f, 0.0f, outputPresent.w, outputPresent.h), Recti(Pointi(0, 0), outputPresent));
            drawTextureLayer(framebufferTextures[0], interfaceLayerSize(), fullscreenInterfaceSource(), Recti(Pointi(0, 0), outputPresent));
        } else {
            glBlitFramebuffer(0, 0, frameLayout.sceneSize.w, frameLayout.sceneSize.h,
                              frameLayout.presentRect.x, frameLayout.presentRect.y,
                              frameLayout.presentRect.x + frameLayout.presentRect.w, frameLayout.presentRect.y + frameLayout.presentRect.h,
                              GL_COLOR_BUFFER_BIT, GL_NEAREST);
            glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);

            _sceneTargetActive = false;
            drawInterfaceLayer(frameLayout.presentRect);
        }
        _sceneBegunThisFrame = false;
        _pausedWorld = false;
        return;
    }

    if (outputRender != outputPresent) {
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
        glDisable(GL_SCISSOR_TEST);

        glViewport(0, 0, outputPresent.w, outputPresent.h);
        glClearColor(0.0, 0.0, 0.0, 1.0);
        glClearDepthf(1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        float ratio_width = (float)outputPresent.w / outputRender.w;
        float ratio_height = (float)outputPresent.h / outputRender.h;
        float ratio = std::min(ratio_width, ratio_height);

        float w = outputRender.w * ratio;
        float h = outputRender.h * ratio;

        Recti rect;
        rect.x = (float)outputPresent.w / 2 - w / 2;
        rect.y = (float)outputPresent.h / 2 - h / 2;
        rect.w = w;
        rect.h = h;

        GLenum filter = config->graphics.RenderFilter.value() == 1 ? GL_LINEAR : GL_NEAREST;
        glBindFramebuffer(GL_READ_FRAMEBUFFER, framebuffer);
        glBlitFramebuffer(0, 0, outputRender.w, outputRender.h, rect.x, rect.y, rect.w + rect.x, rect.h + rect.y, GL_COLOR_BUFFER_BIT, filter);
        glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
    }

    _sceneBegunThisFrame = false;
    _pausedWorld = false;
}

void OpenGLRenderer::swapBuffers() {
    if (outputRender != outputPresent) {
        glEnable(GL_SCISSOR_TEST);
        glViewport(0, 0, outputRender.w, outputRender.h);
    }

    openGLContext->swapBuffers();

    if (!_texturesForDeletion.empty()) {
        glDeleteTextures(_texturesForDeletion.size(), _texturesForDeletion.data());
        _texturesForDeletion.clear();
    }

    if (config->graphics.FPSLimit.value() > 0)
        _frameLimiter.tick(config->graphics.FPSLimit.value());
}

void OpenGLRenderer::Present() {
    flushAndScale();
    swapBuffers();
}

void OpenGLRenderer::DrawOutdoorBuildings() {
    // shader
    // verts are streamed to gpu as required
    // textures can be different sizes

    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glFrontFace(GL_CCW);

    _set_3d_projection_matrix();
    _set_3d_modelview_matrix();

    if (!_outbuildBuffers[0]) {
        // initialize vertex vectors
        for (int i = 0; i < 16; i++)
            _outbuildVertices[i].clear();

        // reserve first 7 layers for water tiles in unit 0
        std::shared_ptr<GraphicsImage> wtrtexture = assets->getBitmap("HDWTR000");
        //terraintexmap.insert(std::make_pair("wtrtyl", terraintexmap.size()));
        //numterraintexloaded[0]++;
        outbuildtexturewidths[0] = wtrtexture->width();
        outbuildtextureheights[0] = wtrtexture->height();

        for (int buff = 0; buff < 7; buff++) {
            std::string container_name = fmt::format("HDWTR{:03}", buff);
            outbuildtexmap.insert(std::make_pair(container_name, outbuildtexmap.size()));
            numoutbuildtexloaded[0]++;
        }





        for (BSPModel &model : pOutdoor->pBModels) {
            //int reachable;
            //if (IsBModelVisible(&model, &reachable)) {
            if (!model.faces.empty()) {
                for (int faceId : model.faces) {
                    BLVFace &face = pOutdoor->faces[faceId];
                    if (!face.Invisible()) {
                        // TODO(pskelton): Same as indoors. When ODM and BLV face is combined - seperate out function

                        // TODO(yoctozepto, pskelton): we should probably try to handle these faces as they are otherwise marked as visible (see also BSPRenderer)
                        if (!face.GetTexture()) continue;
                        std::shared_ptr<GraphicsImage> tex = face.GetTexture();

                        std::string texname = tex->name();

                        Duration animLength;
                        Duration frame;
                        if (face.IsAnimated()) {
                            tex = pTextureFrameTable->animationFrame(face.animationId, frame);
                            animLength = pTextureFrameTable->animationLength(face.animationId);
                            texname = tex->name();
                        }
                        // gather up all texture and shaderverts data

                        //auto tile = pOutdoor->getTileDescByGrid(x, y);

                        int texunit = 0;
                        int texlayer = 0;
                        int attribflags = 0;

                        if (face.attributes & FACE_IsFluid)
                            attribflags |= 2;
                        if (face.attributes & FACE_INDOOR_SKY)
                            attribflags |= 0x400;

                        if (face.attributes & FACE_FlowDown) {
                            attribflags |= 0x400;
                        } else if (face.attributes & FACE_FlowUp) {
                            attribflags |= 0x800;
                        }

                        if (face.attributes & FACE_FlowRight) {
                            attribflags |= 0x2000;
                        } else if (face.attributes & FACE_FlowLeft) {
                            attribflags |= 0x1000;
                        }

                        if (face.attributes & FACE_IsLava)
                            attribflags |= 0x4000;

                        // loop while running down animlength with frame animtimes
                        do {
                            // check if tile->name is already in list
                            auto mapiter = outbuildtexmap.find(texname);
                            if (mapiter != outbuildtexmap.end()) {
                                // if so, extract unit and layer
                                int unitlayer = mapiter->second;
                                texlayer = unitlayer & 0xFF;
                                texunit = (unitlayer & 0xFF00) >> 8;
                            } else if (texname == "wtrtyl") {
                                // water tile
                                texunit = 0;
                                texlayer = 0;
                            } else {
                                // else need to add it
                                std::shared_ptr<GraphicsImage> thistexture = assets->getBitmap(texname);
                                int width = thistexture->width();
                                int height = thistexture->height();
                                // check size to see what unit it needs
                                int i;
                                for (i = 0; i < 16; i++)
                                    if ((outbuildtexturewidths[i] == width && outbuildtextureheights[i] == height) || outbuildtexturewidths[i] == 0)
                                        break;

                                if (i == 16) {
                                    MM_WARNING("Texture unit full - draw building!");
                                    texunit = 0;
                                    texlayer = 0;
                                } else {
                                    if (outbuildtexturewidths[i] == 0) {
                                        outbuildtexturewidths[i] = width;
                                        outbuildtextureheights[i] = height;
                                    }

                                    texunit = i;
                                    texlayer = numoutbuildtexloaded[i];

                                    // encode unit and layer together
                                    int encode = (texunit << 8) | texlayer;

                                    if (numoutbuildtexloaded[i] < 256) {
                                        // intsert into tex map
                                        outbuildtexmap.insert(std::make_pair(texname, encode));
                                        numoutbuildtexloaded[i]++;
                                    } else {
                                        MM_WARNING("Texture layer full - draw building!");
                                        texunit = 0;
                                        texlayer = 0;
                                    }
                                }
                            }

                            if (face.IsAnimated()) {
                                // TODO(pskelton): any instances where animTime is not consistent would need checking
                                frame += pTextureFrameTable->animationFrameLength(face.animationId);
                                tex = pTextureFrameTable->animationFrame(face.animationId, frame);
                                if (!tex) break;
                                texname = tex->name();
                            }
                        } while (animLength > frame);

                        face.texunit = texunit;
                        face.texlayer = texlayer;
                    }
                }
            }
            //}
        }

        for (int l = 0; l < 16; l++) {
            _outbuildBuffers[l].reset(GL_DYNAMIC_DRAW,
                &ShaderVertex::pos, &ShaderVertex::texuv, &ShaderVertex::texturelayer,
                &ShaderVertex::normal, &ShaderVertex::attribs);
        }

        // texture set up

        // loop over all units
        for (int unit = 0; unit < 16; unit++) {
            assert(numoutbuildtexloaded[unit] <= 256);
            // skip if textures are empty
            if (numoutbuildtexloaded[unit] == 0) continue;

            glGenTextures(1, &outbuildtextures[unit]);
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D_ARRAY, outbuildtextures[unit]);

            // create blank memory for later texture submission
            glTexImage3D(GL_TEXTURE_2D_ARRAY, 0, GL_RGBA8, outbuildtexturewidths[unit], outbuildtextureheights[unit], numoutbuildtexloaded[unit], 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
            std::map<std::string, int>::iterator it = outbuildtexmap.begin();
            while (it != outbuildtexmap.end()) {
                // skip if wtrtyl
                //if ((it->first).substr(0, 6) == "wtrtyl") {
                //    std::cout << "skipped  " << it->first << std::endl;
                 //   it++;
                 //   continue;
                //}

                int comb = it->second;
                int tlayer = comb & 0xFF;
                int tunit = (comb & 0xFF00) >> 8;

                if (tunit == unit) {
                    // get texture
                    std::shared_ptr<GraphicsImage> texture = assets->getBitmap(it->first);

                    glTexSubImage3D(GL_TEXTURE_2D_ARRAY,
                        0,
                        0, 0, tlayer,
                        outbuildtexturewidths[unit], outbuildtextureheights[unit], 1,
                        GL_RGBA,
                        GL_UNSIGNED_BYTE,
                        texture->rgba().pixels().data());
                }

                it++;
            }

            //iterate through terrain tex map
            //ignore wtrtyl
            //laod in

            //auto tile = pOutdoor->getTileDescByGrid(0, 0);
            //bool border = tile->IsWaterBorderTile();


            glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_S, GL_REPEAT);
            glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_T, GL_REPEAT);

            glGenerateMipmap(GL_TEXTURE_2D_ARRAY);
        }
    }

        // else update verts - blank store
        for (int i = 0; i < 16; i++)
            _outbuildVertices[i].clear();

        for (BSPModel &model : pOutdoor->pBModels) {
            bool reachable;
            if (IsBModelVisible(&model, 256, &reachable)) {
                //if (model.index == 35) continue;
                if (!model.faces.empty()) {
                    for (int faceId : model.faces) {
                        BLVFace &face = pOutdoor->faces[faceId];
                        if (face.vertexIds.size() < 3)
                            continue; // Collapsed to a line or a point by dropDuplicateFaceVertices, e.g. the Harmondale well.
                        if (!face.Invisible()) {
                            if (pCamera3D->is_face_faced_to_camera(&face)) {
                                int texunit = 0;
                                int texlayer = 0;

                                if (face.IsAnimated()) {
                                    texlayer = -1;
                                    texunit = -1;
                                } else {
                                    texlayer = face.texlayer;
                                    texunit = face.texunit;
                                }

                                if (texlayer == -1) { // Animated, retextured since the texture arrays were built, or hidden when they were.
                                    const std::shared_ptr<GraphicsImage> &tex = face.GetTexture();
                                    std::string texname = tex->name();
                                    auto mapiter = outbuildtexmap.find(texname);
                                    if (mapiter != outbuildtexmap.end()) {
                                        int unitlayer = mapiter->second;
                                        face.texlayer = texlayer = unitlayer & 0xFF;
                                        face.texunit = texunit = (unitlayer & 0xFF00) >> 8;
                                    } else {
                                        MM_WARNING("Texture not found in map!");
                                        // TODO(pskelton): set to water for now - fountains in walls of mist
                                        texlayer = face.texlayer = 0;
                                        texunit = face.texunit = 0;
                                    }
                                }

                                int attribflags = 0;

                                if (face.attributes & FACE_IsFluid)
                                    attribflags |= 2;
                                if (face.attributes & FACE_INDOOR_SKY)
                                    attribflags |= 0x400;

                                if (face.attributes & FACE_FlowDown) {
                                    attribflags |= 0x400;
                                } else if (face.attributes & FACE_FlowUp) {
                                    attribflags |= 0x800;
                                }

                                if (face.attributes & FACE_FlowRight) {
                                    attribflags |= 0x2000;
                                } else if (face.attributes & FACE_FlowLeft) {
                                    attribflags |= 0x1000;
                                }

                                if (face.attributes & FACE_IsLava)
                                    attribflags |= 0x4000;

                                if (face.attributes & FACE_OUTLINED || (face.attributes & FACE_IsSecret) && engine->is_saturate_faces)
                                    attribflags |= 0x00010000;

                                // load up verts here
                                for (int z = 0; z < (face.vertexIds.size() - 2); z++) {
                                    // 123, 134, 145, 156..

                                    // copy first
                                    ShaderVertex &v0 = _outbuildVertices[texunit].emplace_back();
                                    v0.pos = pOutdoor->vertices[face.vertexIds[0]];
                                    v0.texuv = Vec2f(face.textureUs[0] + face.textureDeltaU,
                                                     face.textureVs[0] + face.textureDeltaV);
                                    v0.texturelayer = texlayer;
                                    v0.normal = face.facePlane.normal;
                                    v0.attribs = attribflags;

                                    // copy other two (z+1)(z+2)
                                    for (unsigned i = 1; i < 3; ++i) {
                                        ShaderVertex &v = _outbuildVertices[texunit].emplace_back();
                                        v.pos = pOutdoor->vertices[face.vertexIds[z + i]];
                                        v.texuv = Vec2f(face.textureUs[z + i] + face.textureDeltaU,
                                                        face.textureVs[z + i] + face.textureDeltaV);
                                        v.texturelayer = texlayer;
                                        v.normal = face.facePlane.normal;
                                        v.attribs = attribflags;
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }

        for (int l = 0; l < 16; l++)
            if (!_outbuildVertices[l].empty())
                _outbuildBuffers[l].update(_outbuildVertices[l]);

    // terrain debug
    if (config->debug.Terrain.value())
        // TODO: OpenGL ES doesn't provide wireframe functionality so enable it only for classic OpenGL for now
        if (!OpenGLES)
            glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);

    outbuildshader.use();

    // set base uniforms
    OutBuildUniforms uniforms;
    uniforms.projection = projmat;
    uniforms.view = viewmat;
    uniforms.cameraPos = Vec3f(pCamera3D->vCameraPos.x, pCamera3D->vCameraPos.y, pCamera3D->vCameraPos.z);
    uniforms.fog = fog;
    uniforms.gamma = gamma;
    uniforms.waterframe = waterAnimationFrame();
    uniforms.flowtimer = animTimer->time().realtimeMilliseconds() >> 4;
    uniforms.flowtimerms = animTimer->time().realtimeMilliseconds();

    // sun lighting stuff
    uniforms.sun = outdoorSunUniforms();

    // TODO(pskelton): this should be a separate function
    // rest of lights stacking
    int num_lights = 0;

    // get party torchlight as priority - can be radius == 0
    if (pMobileLightsStack->uNumLightsActive >= 1) {
        MobileLight &test = pMobileLightsStack->pLights[0];
        Colorf color = test.uLightColor.toColorf();

        uniforms.pointLights[num_lights].type = 2.0f;
        uniforms.pointLights[num_lights].position = test.vPosition;
        uniforms.pointLights[num_lights].ambient = color;
        uniforms.pointLights[num_lights].diffuse = color;
        uniforms.pointLights[num_lights].specular = Colorf(0.0f, 0.0f, 0.0f);
        uniforms.pointLights[num_lights].radius = test.uRadius;
        num_lights++;
    }

    for (int i = 0; i < pStationaryLightsStack->uNumLightsActive; ++i) {
        // maximum 20 lights sent to shader at the moment
        // TODO(pskelton): make this configurable - also lights should be sorted by distance so nearest are used first
        if (num_lights >= 20) break;

        StationaryLight &test = pStationaryLightsStack->pLights[i];
        Colorf color = test.uLightColor.toColorf();

        uniforms.pointLights[num_lights].type = 1.0f;
        uniforms.pointLights[num_lights].position = test.vPosition;
        uniforms.pointLights[num_lights].ambient = color;
        uniforms.pointLights[num_lights].diffuse = color;
        uniforms.pointLights[num_lights].specular = color;
        uniforms.pointLights[num_lights].radius = test.uRadius;
        num_lights++;
    }

    // mobile
    for (int i = 1; i < pMobileLightsStack->uNumLightsActive; ++i) {
        // maximum 20 lights sent to shader at the moment
        // TODO(pskelton): make this configurable - also lights should be sorted by distance so nearest are used first
        if (num_lights >= 20) break;

        MobileLight &test = pMobileLightsStack->pLights[i];
        if (!IsSphereInFrustum(test.vPosition, test.uRadius)) continue;

        Colorf color = test.uLightColor.toColorf();

        uniforms.pointLights[num_lights].type = 2.0f;
        uniforms.pointLights[num_lights].position = test.vPosition;
        uniforms.pointLights[num_lights].ambient = color;
        uniforms.pointLights[num_lights].diffuse = color;
        uniforms.pointLights[num_lights].specular = color;
        uniforms.pointLights[num_lights].radius = test.uRadius;
        num_lights++;
    }

    uniforms.numPointLights = num_lights;
    uniforms.submit(outbuildshader);

    glActiveTexture(GL_TEXTURE0);

    for (int unit = 0; unit < 16; unit++) {
        // skip if textures are empty
        //if (numoutbuildtexloaded[unit] > 0) {
            if (unit == 1)
                glUniform1i(outbuildshader.uniformLocation("watertiles"), GLint(0));

            // draw each set of triangles
            glBindTexture(GL_TEXTURE_2D_ARRAY, outbuildtextures[unit]);
            _outbuildBuffers[unit].bind();
            glDrawArrays(GL_TRIANGLES, 0, _outbuildVertices[unit].size());
            drawcalls++;
        //}
    }

    // unload
    outbuildshader.unuse();
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, 0);

    //end terrain debug
    if (config->debug.Terrain.value())
        // TODO: OpenGL ES doesn't provide wireframe functionality so enable it only for classic OpenGL for now
        if (!OpenGLES)
            glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);

    // TODO(pskelton): clean up
    // need to stack decals
    if (!decal_builder->bloodsplat_container->uNumBloodsplats) return;

    for (BSPModel &model : pOutdoor->pBModels) {
        if (model.faces.empty())
            continue;

        // check for any splat in this models box - if not continue
        bool found = false;
        for (int splat = 0; splat < decal_builder->bloodsplat_container->uNumBloodsplats; ++splat) {
            Bloodsplat *thissplat = &decal_builder->bloodsplat_container->pBloodsplats_to_apply[splat];
            if (model.boundingBox.intersectsCube(thissplat->pos, thissplat->radius)) {
                found = true;
                break;
            }
        }
        if (!found) continue;

        for (int faceId : model.faces) {
            BLVFace &face = pOutdoor->faces[faceId];
            if (face.Invisible())
                continue;

            float _f1 = face.facePlane.normal.x * pOutdoor->vSunlight.x + face.facePlane.normal.y * pOutdoor->vSunlight.y + face.facePlane.normal.z * pOutdoor->vSunlight.z;
            int dimming_level = std::clamp(static_cast<int>(20.0 - floorf(20.0 * _f1 + 0.5f)), 0, 31);

            for (unsigned vertex_id = 1; vertex_id <= face.vertexIds.size(); vertex_id++)
                array_73D150[vertex_id - 1].vWorldPosition = pOutdoor->vertices[face.vertexIds[vertex_id - 1]];

            for (int vertex_id = 0; vertex_id < face.vertexIds.size(); ++vertex_id) {
                memcpy(&VertexRenderList[vertex_id], &array_73D150[vertex_id], sizeof(VertexRenderList[vertex_id]));
                VertexRenderList[vertex_id]._rhw = 1.0 / (array_73D150[vertex_id].vWorldViewPosition.x + 0.0000001);
            }

            decal_builder->ApplyBloodsplatDecalsToFace(&face);
            if (decal_builder->uNumSplatsThisFace > 0) {
                decal_builder->BuildAndApplyDecals(
                    31 - dimming_level, LocationBuildings,
                    face.facePlane,
                    face.vertexIds.size(), VertexRenderList, 0, -1);
            }
        }
    }

    return;



    ///////////////// shader end
}

void OpenGLRenderer::DrawStaticModels() {
    if (!staticModelSource)
        return;

    _set_3d_projection_matrix();
    _set_3d_modelview_matrix();

    _staticModels.draw(staticModelSource, projmat, viewmat, outdoorSunUniforms(), fog, gamma);
}

void OpenGLRenderer::DrawIndoorFaces() {
    // void RenderOpenGL::DrawIndoorBSP() {

        glEnable(GL_CULL_FACE);

        glCullFace(GL_BACK);
        glFrontFace(GL_CCW);

        _set_ortho_projection(1);
        _set_ortho_modelview();

        _set_3d_projection_matrix();
        _set_3d_modelview_matrix();

        if (!_bspBuffers[0]) {
            // initialize vertex vectors
            for (int i = 0; i < 16; i++)
                _bspVertices[i].clear();


            // reserve first 7 layers for water tiles in unit 0
            std::shared_ptr<GraphicsImage> wtrtexture = assets->getBitmap("HDWTR000");
            //terraintexmap.insert(std::make_pair("wtrtyl", terraintexmap.size()));
            //numterraintexloaded[0]++;
            bsptexturewidths[0] = wtrtexture->width();
            bsptextureheights[0] = wtrtexture->height();

            for (int buff = 0; buff < 7; buff++) {
                std::string container_name = fmt::format("HDWTR{:03}", buff);
                bsptexmap.insert(std::make_pair(container_name, bsptexmap.size()));
                bsptexloaded[0]++;
            }


            for (int test = 0; test < pIndoor->faces.size(); test++) {
                BLVFace *face = &pIndoor->faces[test];

                if (face->isPortal())
                    continue;
                // TODO(yoctozepto, pskelton): we should probably try to handle these faces as they are otherwise marked as visible (see also BSPRenderer)
                if (!face->GetTexture())
                    continue;

                // TODO(pskelton): Same as outdoors. When ODM and BLV face is combined - seperate out function
                std::shared_ptr<GraphicsImage> tex = face->GetTexture();
                std::string texname = tex->name();

                Duration animLength;
                Duration frame;
                if (face->IsAnimated()) {
                    tex = pTextureFrameTable->animationFrame(face->animationId, frame);
                    animLength = pTextureFrameTable->animationLength(face->animationId);
                    texname = tex->name();
                }

                int texunit = 0;
                int texlayer = 0;

                // loop while running down animlength with frame animtimes
                do {
                    // check if tile->name is already in list
                    auto mapiter = bsptexmap.find(texname);
                    if (mapiter != bsptexmap.end()) {
                        // if so, extract unit and layer
                        int unitlayer = mapiter->second;
                        // TODO(pskelton): make this a pair/struct rather than encoding
                        texlayer = unitlayer & 0xFF;
                        texunit = (unitlayer & 0xFF00) >> 8;
                    } else if (texname == "wtrtyl") {
                        // water tile
                        texunit = 0;
                        texlayer = 0;
                    } else {
                        // else need to add it
                        std::shared_ptr<GraphicsImage> thistexture = assets->getBitmap(texname);
                        int width = thistexture->width();
                        int height = thistexture->height();
                        // check size to see what unit it needs
                        int i;
                        for (i = 0; i < 16; i++)
                            if ((bsptexturewidths[i] == width && bsptextureheights[i] == height) || bsptexturewidths[i] == 0)
                                break;

                        if (i == 16) {
                            MM_WARNING("Texture unit full - draw Indoor faces!");
                            texunit = 0;
                            texlayer = 0;
                        } else {
                            if (bsptexturewidths[i] == 0) {
                                bsptexturewidths[i] = width;
                                bsptextureheights[i] = height;
                            }

                            texunit = i;
                            texlayer = bsptexloaded[i];

                            // encode unit and layer together
                            int encode = (texunit << 8) | texlayer;

                            if (bsptexloaded[i] < 256) {
                                // intsert into tex map
                                bsptexmap.insert(std::make_pair(texname, encode));
                                bsptexloaded[i]++;
                            } else {
                                MM_WARNING("Texture layer full - draw indoor faces!");
                                texunit = 0;
                                texlayer = 0;
                            }
                        }
                    }

                    if (face->IsAnimated()) {
                        // TODO(pskelton): any instances where animTime is not consistent would need checking
                        frame += pTextureFrameTable->animationFrameLength(face->animationId);
                        tex = pTextureFrameTable->animationFrame(face->animationId, frame);
                        if (!tex) break;
                        texname = tex->name();
                    }
                } while (animLength > frame);

                face->texunit = texunit;
                face->texlayer = texlayer;
            }

            for (int l = 0; l < 16; l++) {
                _bspBuffers[l].reset(GL_DYNAMIC_DRAW,
                    &ShaderVertex::pos, &ShaderVertex::texuv, &ShaderVertex::texturelayer,
                    &ShaderVertex::normal, &ShaderVertex::attribs);
            }

            // texture set up

            // loop over all units
            for (int unit = 0; unit < 16; unit++) {
                assert(bsptexloaded[unit] <= 256);
                // skip if textures are empty
                if (bsptexloaded[unit] == 0) continue;

                glGenTextures(1, &bsptextures[unit]);
                glActiveTexture(GL_TEXTURE0);
                glBindTexture(GL_TEXTURE_2D_ARRAY, bsptextures[unit]);
                glTexImage3D(GL_TEXTURE_2D_ARRAY, 0, GL_RGBA8, bsptexturewidths[unit], bsptextureheights[unit], bsptexloaded[unit], 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);

                std::map<std::string, int>::iterator it = bsptexmap.begin();
                while (it != bsptexmap.end()) {
                    int comb = it->second;
                    int tlayer = comb & 0xFF;
                    int tunit = (comb & 0xFF00) >> 8;

                    if (tunit == unit) {
                        // get texture
                        std::shared_ptr<GraphicsImage> texture = assets->getBitmap(it->first);

                        glTexSubImage3D(GL_TEXTURE_2D_ARRAY,
                            0,
                            0, 0, tlayer,
                            bsptexturewidths[unit], bsptextureheights[unit], 1,
                            GL_RGBA,
                            GL_UNSIGNED_BYTE,
                            texture->rgba().pixels().data());

                        //numterraintexloaded[0]++;
                    }

                    it++;
                }




                glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
                glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
                glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_S, GL_REPEAT);
                glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_T, GL_REPEAT);

                glGenerateMipmap(GL_TEXTURE_2D_ARRAY);
            }
        }


            // update verts - blank store
            for (int i = 0; i < 16; i++)
                _bspVertices[i].clear();

            bool drawnsky = false;

            for (unsigned i = 0; i < pBspRenderer->num_faces; ++i) {
                int uFaceID = pBspRenderer->faces[i].uFaceID;
                BLVFace *face = &pIndoor->faces[uFaceID];

                float skymodtimex = 0;
                float skymodtimey = 0;
                if (face->Indoor_sky()) {
                    if (face->polygonType != POLYGON_InBetweenFloorAndWall && face->polygonType != POLYGON_Floor) {
                        // draw forced perspective sky
                        DrawIndoorSky(uFaceID);
                        continue;
                    } else {
                        // TODO(pskelton): check tickcount usage here
                        skymodtimex = (platform->tickCount() / 32.0f) - pCamera3D->vCameraPos.x;
                        skymodtimey = (platform->tickCount() / 32.0f) + pCamera3D->vCameraPos.y;
                    }
                }

                ++pBLVRenderParams->uNumFacesRenderedThisFrame;
                // load up verts here
                int texlayer = 0;
                int texunit = 0;
                int attribflags = 0;

                if (face->attributes & FACE_IsFluid)
                    attribflags |= 2;

                if (face->attributes & FACE_FlowDown) {
                    attribflags |= 0x400;
                } else if (face->attributes & FACE_FlowUp) {
                    attribflags |= 0x800;
                }

                if (face->attributes & FACE_FlowRight) {
                    attribflags |= 0x2000;
                } else if (face->attributes & FACE_FlowLeft) {
                    attribflags |= 0x1000;
                }

                if (face->attributes & FACE_IsLava)
                    attribflags |= 0x4000;

                if (face->attributes & FACE_OUTLINED || (face->attributes & FACE_IsSecret) && engine->is_saturate_faces)
                    attribflags |= 0x00010000;

                if (face->IsAnimated()) {
                    texlayer = -1;
                    texunit = -1;
                } else {
                    texlayer = face->texlayer;
                    texunit = face->texunit;
                }

                if (texlayer == -1) { // Animated, or retextured since the texture arrays were built.
                    const std::shared_ptr<GraphicsImage> &tex = face->GetTexture();
                    std::string texname = tex->name();
                    auto mapiter = bsptexmap.find(texname);
                    if (mapiter != bsptexmap.end()) {
                        int unitlayer = mapiter->second;
                        face->texlayer = texlayer = unitlayer & 0xFF;
                        face->texunit = texunit = (unitlayer & 0xFF00) >> 8;
                    } else {
                        MM_WARNING("Texture not found in map!");
                        // TODO(pskelton): set to water for now - fountains in walls of mist
                        texlayer = face->texlayer = 0;
                        texunit = face->texunit = 0;
                    }
                }


                for (int z = 0; z < (face->vertexIds.size() - 2); z++) {
                    // 123, 134, 145, 156..

                    // copy first
                    ShaderVertex &v0 = _bspVertices[texunit].emplace_back();
                    v0.pos = pIndoor->vertices[face->vertexIds[0]];
                    v0.texuv = Vec2f(face->textureUs[0] + face->textureDeltaU,
                                     face->textureVs[0] + face->textureDeltaV);
                    if (face->Indoor_sky()) {
                        v0.texuv.x = (skymodtimex + v0.texuv.x) * 0.25f;
                        v0.texuv.y = (skymodtimey + v0.texuv.y) * 0.25f;
                    }
                    v0.texturelayer = texlayer;
                    v0.normal = face->facePlane.normal;
                    v0.attribs = attribflags;

                    // copy other two (z+1)(z+2)
                    for (unsigned i = 1; i < 3; ++i) {
                        ShaderVertex &v = _bspVertices[texunit].emplace_back();
                        v.pos = pIndoor->vertices[face->vertexIds[z + i]];
                        v.texuv = Vec2f(face->textureUs[z + i] + face->textureDeltaU,
                                        face->textureVs[z + i] + face->textureDeltaV);
                        if (face->Indoor_sky()) {
                            v.texuv.x = (skymodtimex + v.texuv.x) * 0.25f;
                            v.texuv.y = (skymodtimey + v.texuv.y) * 0.25f;
                        }
                        v.texturelayer = texlayer;
                        v.normal = face->facePlane.normal;
                        v.attribs = attribflags;
                    }
                }
            }

            for (int l = 0; l < 16; l++)
                if (!_bspVertices[l].empty())
                    _bspBuffers[l].update(_bspVertices[l]);

            glBindBuffer(GL_ARRAY_BUFFER, 0);

        // terrain debug
        if (config->debug.Terrain.value())
            // TODO: OpenGL ES doesn't provide wireframe functionality so enable it only for classic OpenGL for now
            if (!OpenGLES)
                glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);

        ////
        for (int unit = 0; unit < 16; unit++) {
            // skip if textures are empty
            //if (bsptexloaded[unit] > 0) {
                glActiveTexture(GL_TEXTURE0 + unit);
                glBindTexture(GL_TEXTURE_2D_ARRAY, bsptextures[unit]);
            //}
        }

        //glBindVertexArray(bspVAO);
        //glEnableVertexAttribArray(0);
        //glEnableVertexAttribArray(1);
        //glEnableVertexAttribArray(2);
        //glEnableVertexAttribArray(3);
        //glEnableVertexAttribArray(4);

        bspshader.use();

        // set base uniforms
        BSPUniforms uniforms;
        uniforms.projection = projmat;
        uniforms.view = viewmat;
        uniforms.cameraPos = Vec3f(pCamera3D->vCameraPos.x, pCamera3D->vCameraPos.y, pCamera3D->vCameraPos.z);
        uniforms.gamma = gamma;
        uniforms.waterframe = waterAnimationFrame();
        uniforms.flowtimer = animTimer->time().realtimeMilliseconds() >> 4;
        uniforms.flowtimerms = animTimer->time().realtimeMilliseconds();

        // lighting stuff
        int16_t mintest = 0;
        for (int i = 0; i < pIndoor->sectors.size(); i++)
            mintest = std::max(mintest, pIndoor->sectors[i].minAmbientLightLevel);
        int uCurrentAmbientLightLevel = (DEFAULT_AMBIENT_LIGHT_LEVEL + mintest);
        float ambient = (248.0f - (uCurrentAmbientLightLevel << 3)) / 255.0f;
        float diffuseon = 0.0f;

        uniforms.sun.direction = Vec3f(0, 0, 0);
        uniforms.sun.ambient = Colorf(ambient, ambient, ambient);
        uniforms.sun.diffuse = Colorf(diffuseon * (ambient + 0.3f), diffuseon * (ambient + 0.3f), diffuseon * (ambient + 0.3f));
        uniforms.sun.specular = Colorf(diffuseon * 1.0f, diffuseon * 0.8f, 0.0f);

        // point lights - fspointlights
        // rest of lights stacking
        int num_lights = 0;

        // get party torchlight as priority
        if (pMobileLightsStack->uNumLightsActive >= 1) {
            MobileLight &test = pMobileLightsStack->pLights[0];
            Colorf color = test.uLightColor.toColorf();

            uniforms.pointLights[num_lights].type = 2.0f;
            uniforms.pointLights[num_lights].position = test.vPosition;
            uniforms.pointLights[num_lights].ambient = color;
            uniforms.pointLights[num_lights].diffuse = color;
            uniforms.pointLights[num_lights].specular = Colorf(0.0f, 0.0f, 0.0f);
            uniforms.pointLights[num_lights].radius = test.uRadius;
            num_lights++;
        }

        // stack the static lights next (wall torches)
        for (int i = 0; i < pStationaryLightsStack->uNumLightsActive; ++i) {
            if (num_lights >= 40) break;

            StationaryLight &test = pStationaryLightsStack->pLights[i];

            // is this on the sector list
            bool onlist = pBspRenderer->isSectorVisible(test.uSectorID);

            // does light sphere collide with current sector
            // expanded current sector
            bool fromexpanded = false;
            if (pIndoor->sectors[pBLVRenderParams->uPartySectorID].boundingBox.intersectsCube(test.vPosition, test.uRadius)) {
                onlist = true;
                fromexpanded = true;
            }

            if (!onlist) continue;

            // cull through viewing frustum
            bool visinfrustum = false;
            if (!fromexpanded) {
                for (int j = 0; j < pBspRenderer->num_nodes; ++j)
                    if (pBspRenderer->nodes[j].uSectorID == test.uSectorID && IsSphereInFrustum(test.vPosition, test.uRadius, pBspRenderer->nodes[j].ViewportNodeFrustum.data()))
                        visinfrustum = true;
            } else {
                if (IsSphereInFrustum(test.vPosition, test.uRadius)) visinfrustum = true;
            }
            if (!visinfrustum) continue;

            Colorf color = test.uLightColor.toColorf();

            uniforms.pointLights[num_lights].type = 1.0f;
            uniforms.pointLights[num_lights].position = test.vPosition;
            uniforms.pointLights[num_lights].ambient = color;
            uniforms.pointLights[num_lights].diffuse = color;
            uniforms.pointLights[num_lights].specular = Colorf(0.0f, 0.0f, 0.0f);
            uniforms.pointLights[num_lights].radius = test.uRadius;
            num_lights++;
        }

        // whatevers left for mobile lights
        for (int i = 1; i < pMobileLightsStack->uNumLightsActive; ++i) {
            if (num_lights >= 40) break;

            // TODO(pskelton): nearest lights should be prioritised
            MobileLight &test = pMobileLightsStack->pLights[i];
            if (!IsSphereInFrustum(test.vPosition, test.uRadius)) continue;

            Colorf color = test.uLightColor.toColorf();

            uniforms.pointLights[num_lights].type = 2.0f;
            uniforms.pointLights[num_lights].position = test.vPosition;
            uniforms.pointLights[num_lights].ambient = color;
            uniforms.pointLights[num_lights].diffuse = color;
            uniforms.pointLights[num_lights].specular = Colorf(0.0f, 0.0f, 0.0f);
            uniforms.pointLights[num_lights].radius = test.uRadius;
            num_lights++;
        }

        uniforms.numPointLights = num_lights;
        uniforms.submit(bspshader);

        // toggle for water faces or not
        glUniform1i(bspshader.uniformLocation("watertiles"), GLint(1));

        glActiveTexture(GL_TEXTURE0);

        for (int unit = 0; unit < 16; unit++) {
            // skip if textures are empty
            //if (numoutbuildtexloaded[unit] > 0) {
            if (unit == 1)
                glUniform1i(bspshader.uniformLocation("watertiles"), GLint(0));

            // draw each set of triangles
            glBindTexture(GL_TEXTURE_2D_ARRAY, bsptextures[unit]);
            _bspBuffers[unit].bind();
            glDrawArrays(GL_TRIANGLES, 0, _bspVertices[unit].size());
            drawcalls++;
            //}
        }

        bspshader.unuse();
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, 0);

        // indoor sky drawing
        if (!_forcePerVertices.empty()) {
            // set forced matrixs
            _set_ortho_projection(1);
            _set_ortho_modelview();

            SkyBillboard.CalcSkyFrustumVec(1, 0, 0, 0, 1, 0);

            DrawForcePerVerts();

            _set_3d_projection_matrix();
            _set_3d_modelview_matrix();
        }


        //end terrain debug
        if (config->debug.Terrain.value())
            // TODO: OpenGL ES doesn't provide wireframe functionality so enable it only for classic OpenGL for now
            if (!OpenGLES)
                glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);

        // stack decals start

        if (!decal_builder->bloodsplat_container->uNumBloodsplats) return;
        RenderVertexSoft static_vertices_buff_in[64]; // buff in

        // loop over faces
        for (int test = 0; test < pIndoor->faces.size(); test++) {
            BLVFace *pface = &pIndoor->faces[test];

            if (pface->isPortal()) continue;
            // TODO(yoctozepto, pskelton): we should probably try to handle these faces as they are otherwise marked as visible (see also BSPRenderer)
            if (!pface->GetTexture()) continue;

            // check if faces is visible
            if (!pBspRenderer->isSectorVisible(pface->sectorId)) continue;

            decal_builder->ApplyBloodsplatDecalsToFace(pface);
            if (!decal_builder->uNumSplatsThisFace) continue;

            // copy to buff in
            for (unsigned i = 0; i < pface->vertexIds.size(); ++i) {
                static_vertices_buff_in[i].vWorldPosition = pIndoor->vertices[pface->vertexIds[i]];
                static_vertices_buff_in[i].u = pface->textureUs[i];
                static_vertices_buff_in[i].v = pface->textureVs[i];
            }

            // blood draw
            decal_builder->BuildAndApplyDecals(uCurrentAmbientLightLevel, LocationIndoors, pface->facePlane,
                pface->vertexIds.size(), static_vertices_buff_in,
                0, pface->sectorId);
        }



        ///////////////////////////////////////////////////////
        // stack decals end

        return;
}

void OpenGLRenderer::Initialize() {
    BaseRenderer::Initialize();

    if (!window)
        throw Exception("Cannot initialize the renderer without a window");

    PlatformOpenGLOptions opts;

    // Set it only on startup as currently we don't support multiple contexts to be able to switch OpenGL<->OpenGLES in the middle of runtime.
    OpenGLES = config->graphics.Renderer.value() == RENDERER_OPENGL_ES;

    if (!OpenGLES) {
        // Use OpenGL 4.1 core
        opts.versionMajor = 4;
        opts.versionMinor = 1;
        opts.profile = GL_PROFILE_CORE;
    } else {
        // Use OpenGL ES 3.2
        opts.versionMajor = 3;
        opts.versionMinor = 2;
        opts.profile = GL_PROFILE_ES;
    }

    // Turn on 24bit Z buffer.
    // You may need to change this to 16 or 32 for your system
    opts.depthBits = 24;
    opts.stencilBits = 8;

    opts.vsyncMode = config->graphics.VSync.value() ? GL_VSYNC_ADAPTIVE : GL_VSYNC_NONE;

    application->initializeOpenGLContext(opts);

    auto gladLoadFunc = [](void *ptr, const char *name) {
        return reinterpret_cast<GLADapiproc>(static_cast<PlatformOpenGLContext *>(ptr)->getProcAddress(name));
    };

    int version;
    if (OpenGLES) {
        version = gladLoadGLES2UserPtr(gladLoadFunc, openGLContext);
    } else {
        version = gladLoadGLUserPtr(gladLoadFunc, openGLContext);
    }

    auto glGetStringSafe = [] (int id) {
        // Need this wrapper b/c glGetString can return nullptr, actually happens under OpenGL 1.1 when called for
        // GL_SHADING_LANGUAGE_VERSION.
        const char *result = reinterpret_cast<const char *>(glGetString(id));
        return result ? result : "???";
    };

    if (!version) {
        MM_ERROR("GLAD: Failed to initialize the OpenGL loader");
    } else {
        MM_INFO("OpenGL version: {}.{}", GLAD_VERSION_MAJOR(version), GLAD_VERSION_MINOR(version));
        MM_INFO("OpenGL version string: {}", glGetStringSafe(GL_VERSION));
        MM_INFO("GLSL version: {}", glGetStringSafe(GL_SHADING_LANGUAGE_VERSION));
        // TODO(captainurist): this is probably the place to check OpenGL version & exit.
        //                     openenroth requires opengl core 4.1 or opengles 3.2 capable gpu to run.
    }

    gladSetGLPostCallback(GL_Check_Errors);

    if (!Reinitialize(true))
        throw Exception("Renderer failed to initialize");
}

bool OpenGLRenderer::Reinitialize(bool firstInit) {
    BaseRenderer::Reinitialize(firstInit);

    glClearColor(0.0f, 0.0f, 0.0f, 1.0f); // Black Background
    glClearDepthf(1.0f);

    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);

    if (firstInit) // Clear only on first init as it will introduce brief black artifacts on window resize.
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    GLuint oldSceneFramebuffer = sceneFramebuffer;
    GLuint oldSceneTextures[2] = {sceneFramebufferTextures[0], sceneFramebufferTextures[1]};
    Sizei oldSceneSize = sceneFramebufferSize;
    bool preserveScene = frameLayout.fullscreenHud && oldSceneFramebuffer != 0 && oldSceneSize.w > 0 && oldSceneSize.h > 0;

    glDeleteFramebuffers(1, &framebuffer);
    glDeleteTextures(2, framebufferTextures);
    if (!preserveScene) {
        glDeleteFramebuffers(1, &oldSceneFramebuffer);
        glDeleteTextures(2, oldSceneTextures);
    }
    sceneFramebuffer = 0;
    sceneFramebufferTextures[0] = 0;
    sceneFramebufferTextures[1] = 0;
    sceneFramebufferSize = {0, 0};

    glGenFramebuffers(1, &framebuffer);
    glGenTextures(2, framebufferTextures);

    Sizei layerSize = interfaceLayerSize();

    glBindTexture(GL_TEXTURE_2D, framebufferTextures[0]);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, layerSize.w, layerSize.h, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    glBindTexture(GL_TEXTURE_2D, 0);

    glBindTexture(GL_TEXTURE_2D, framebufferTextures[1]);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, layerSize.w, layerSize.h, 0, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, NULL);
    glBindTexture(GL_TEXTURE_2D, 0);

    if (frameLayout.isLayered()) {
        glGenFramebuffers(1, &sceneFramebuffer);
        glGenTextures(2, sceneFramebufferTextures);

        glBindTexture(GL_TEXTURE_2D, sceneFramebufferTextures[0]);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, frameLayout.sceneSize.w, frameLayout.sceneSize.h, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
        glBindTexture(GL_TEXTURE_2D, 0);

        glBindTexture(GL_TEXTURE_2D, sceneFramebufferTextures[1]);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, frameLayout.sceneSize.w, frameLayout.sceneSize.h, 0, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, NULL);
        glBindTexture(GL_TEXTURE_2D, 0);

        GLint previousFramebuffer = 0;
        glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &previousFramebuffer);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, sceneFramebuffer);
        glFramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, sceneFramebufferTextures[0], 0);
        glFramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, sceneFramebufferTextures[1], 0);
        GL_Check_Framebuffer(__FUNCTION__);
        sceneFramebufferSize = frameLayout.sceneSize;

        glDisable(GL_SCISSOR_TEST);
        glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
        glClearDepthf(1.0f);
        if (preserveScene) {
            glClear(GL_DEPTH_BUFFER_BIT);
            glBindFramebuffer(GL_READ_FRAMEBUFFER, oldSceneFramebuffer);
            glBlitFramebuffer(0, 0, oldSceneSize.w, oldSceneSize.h,
                              0, 0, frameLayout.sceneSize.w, frameLayout.sceneSize.h,
                              GL_COLOR_BUFFER_BIT, GL_LINEAR);
            glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
        } else {
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        }
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, previousFramebuffer);
    }

    if (preserveScene) {
        glDeleteFramebuffers(1, &oldSceneFramebuffer);
        glDeleteTextures(2, oldSceneTextures);
    }

    glDeleteFramebuffers(1, &panelsFramebuffer);
    glDeleteTextures(1, &panelsTexture);
    panelsFramebuffer = 0;
    panelsTexture = 0;

    if (frameLayout.fullscreenHud) {
        glGenFramebuffers(1, &panelsFramebuffer);
        glGenTextures(1, &panelsTexture);

        glBindTexture(GL_TEXTURE_2D, panelsTexture);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, outputPresent.w, outputPresent.h, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
        glBindTexture(GL_TEXTURE_2D, 0);

        GLint previousFramebuffer = 0;
        glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &previousFramebuffer);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, panelsFramebuffer);
        glFramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, panelsTexture, 0);
        GL_Check_Framebuffer(__FUNCTION__);

        glDisable(GL_SCISSOR_TEST);
        glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, previousFramebuffer);
    }

    glViewport(0, 0, outputRender.w, outputRender.h);
    glScissor(0, 0, outputRender.w, outputRender.h);
    glEnable(GL_SCISSOR_TEST);

    this->clipRect = frameLayout.fullscreenHud ? frameLayout.logicalRect : Recti(Pointi(0, 0), outputRender);
    _sceneTargetActive = false;
    _sceneBegunThisFrame = false;
    _pausedWorld = false;
    _panelsLayerUsed = false;

    // PostInitialization();

    // check gpu gl capability params
    GLint maxTextureSize = 0;
    glGetIntegerv(GL_MAX_TEXTURE_SIZE, &maxTextureSize);
    assert(maxTextureSize >= 512);
    GLint maxTextureLayers = 0;
    glGetIntegerv(GL_MAX_ARRAY_TEXTURE_LAYERS, &maxTextureLayers);
    assert(maxTextureLayers >= 256);
    GLint maxTextureUnits = 0;
    glGetIntegerv(GL_MAX_TEXTURE_IMAGE_UNITS, &maxTextureUnits);
    assert(maxTextureUnits >= 16);
    GLint maxFragmentUniformComponents = 0;
    glGetIntegerv(GL_MAX_FRAGMENT_UNIFORM_COMPONENTS, &maxFragmentUniformComponents);
    assert(maxFragmentUniformComponents >= 1024);
    GLint maxCombinedTextureUnits = 0;
    glGetIntegerv(GL_MAX_COMBINED_TEXTURE_IMAGE_UNITS, &maxCombinedTextureUnits);
    assert(maxCombinedTextureUnits >= 80);

    if (firstInit && !ReloadShaders())
        return false;

    if (config->window.ReloadTex.value()) {
        // Added config option for this - may not always be required - #199 no longer replicates on windows??
        // TODO(pskelton): Needs testings on other platforms
        assets->releaseAllTextures();
        if (pOutdoor) {
            pOutdoor->vegetation.releaseAtlasRenderId();
            pOutdoor->vegetation.releaseCanopyRenderId();
            pOutdoor->vegetation.releaseRegionBuffers();
        }
        ReleaseTerrain();
        ReleaseBSP();
    }

    return true;
}

bool OpenGLRenderer::ReloadShaders() {
    MM_INFO("Reloading shaders...");

    ReleaseTerrain();
    ReleaseBSP();
    _staticModels.release();

    _textBuffer.reset();
    _textVertices.clear();

    _lineBuffer.reset();
    _lineVertices.clear();

    _twodBuffer.reset();
    _twodVertices.clear();

    _billboardBuffer.reset();
    if (paltex2D) {
        glDeleteTextures(1, &paltex2D);
        paltex2D = 0;
    }

    _billboardBuffer.reset();
    _billboardVertices.clear();

    _decalBuffer.reset();
    _decalVertices.clear();

    _forcePerBuffer.reset();
    _forcePerVertices.clear();

    const std::initializer_list<std::tuple<OpenGLShader *, std::string_view, std::string_view>> shaders = {
        {&terrainshader,    "glterrain",        "Terrain"},
        {&canopyshader,     "glcanopy",         "Canopy"},
        {&outbuildshader,   "gloutbuild",       "Outdoor buildings"},
        {&bspshader,        "glbspshader",      "Indoor BSP"},
        {&textshader,       "gltextshader",     "Text"},
        {&lineshader,       "gllinesshader",    "Lines"},
        {&twodshader,       "gltwodshader",     "2D"},
        {&billbshader,      "glbillbshader",    "Billboards"},
        {&vegetationshader, "glvegetationshader", "Vegetation"},
        {&decalshader,      "gldecalshader",    "Decals"},
        {&forcepershader,   "glforcepershader", "Forced perspective"},
        {&_staticModels.shader(), "glmodel",    "Static models"},
        {&grounddecalshader, "glgrounddecal", "Ground decals"}
    };

    SubFileSystem shadersFs("shaders", dfs);

    for (const auto &[shader, fileName, readableName] : shaders) {
        if (!shader->load(shadersFs.read(fmt::format("{}.vert", fileName)),
                          shadersFs.read(fmt::format("{}.frag", fileName)), OpenGLES, &shadersFs)) {
            platform->showMessageBox("CRITICAL ERROR: shader compilation failure",
                                     fmt::format("{} shader failed to compile!\nPlease consult the log and consider issuing a bug report!", readableName));
            return false;
        }
    }

    MM_INFO("Shaders reloaded.");
    return true;
}

bool OpenGLRenderer::initOverlays() {
    ImGui_ImplOpenGL3_Init();
    return true;
}

void OpenGLRenderer::shutdownOverlays() {
    ImGui_ImplOpenGL3_Shutdown();
}

void OpenGLRenderer::beginOverlays() {
    ImGui_ImplOpenGL3_NewFrame();
}

void OpenGLRenderer::endOverlays() {
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
}

void OpenGLRenderer::ReleaseTerrain() {
    /*GLuint terrainVBO, terrainVAO;
    GLuint terraintextures[8];
    unsigned numterraintexloaded[8];
    unsigned terraintexturesizes[8];
    std::map<std::string, int> terraintexmap;*/

    terraintexmap.clear();
    _terrainVertices.clear();
    releaseGroundDetail();

    for (int i = 0; i < 8; i++) {
        glDeleteTextures(1, &terraintextures[i]);
        terraintextures[i] = 0;
        numterraintexloaded[i] = 0;
        terraintexturesizes[i] = 0;
    }

    _terrainOpaqueBuffer.reset();
    _terrainWaterBuffer.reset();
    _terrainOpaqueVertexCount = 0;
    _terrainWaterVertexCount = 0;
    _terrainWaterMinZ = 0.0f;

    _canopyBuffer.reset();
    _canopyRevision = 0;

    /*GLuint outbuildVBO, outbuildVAO;
    GLuint outbuildtextures[8];
    unsigned numoutbuildtexloaded[8];
    unsigned outbuildtexturewidths[8];
    unsigned outbuildtextureheights[8];
    std::map<std::string, int> outbuildtexmap;*/

    outbuildtexmap.clear();

    for (int i = 0; i < 16; i++) {
        glDeleteTextures(1, &outbuildtextures[i]);
        outbuildtextures[i] = 0;
        numoutbuildtexloaded[i] = 0;
        outbuildtexturewidths[i] = 0;
        outbuildtextureheights[i] = 0;
        _outbuildBuffers[i].reset();
        _outbuildVertices[i].clear();
    }
}

void OpenGLRenderer::ReleaseBSP() {
    /*GLuint bspVBO, bspVAO;
    GLuint bsptextures[16];
    unsigned bsptexloaded[16];
    unsigned bsptexturewidths[16];
    unsigned bsptextureheights[16];
    std::map<std::string, int> bsptexmap;*/

    bsptexmap.clear();

    for (int i = 0; i < 16; i++) {
        glDeleteTextures(1, &bsptextures[i]);
        bsptextures[i] = 0;
        bsptexloaded[i] = 0;
        bsptexturewidths[i] = 0;
        bsptextureheights[i] = 0;
        _bspBuffers[i].reset();
        _bspVertices[i].clear();
    }
}


void OpenGLRenderer::DrawTwodVerts() {
    if (_twodVertices.empty()) return;

    Recti savedClipRect = this->clipRect;
    ResetUIClipRect();

    if (!_twodBuffer) {
        _twodBuffer.reset(GL_DYNAMIC_DRAW,
            &TwoDVertex::pos,
            &TwoDVertex::texuv,
            &TwoDVertex::color,
            &TwoDVertex::texid,
            &TwoDVertex::paletteid);
    }

    ensurePaletteTexture();

    _twodBuffer.update(_twodVertices);
    _twodBuffer.bind();

    twodshader.use();

    // set sampler to palette
    glActiveTexture(GL_TEXTURE0 + PALETTE_TEXTURE_UNIT);
    glBindTexture(GL_TEXTURE_2D, paltex2D);

    glActiveTexture(GL_TEXTURE0);

    glEnable(GL_BLEND);
    if (frameLayout.isLayered())
        glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    else
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    TwoDUniforms uniforms;
    uniforms.projection = projmat;
    uniforms.view = viewmat;
    uniforms.paltex2D = PALETTE_TEXTURE_UNIT;
    uniforms.submit(twodshader);

    size_t offset = 0;
    while (offset < _twodVertices.size()) {
        // set texture
        GLfloat thistex = _twodVertices[offset].texid;
        glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(_twodVertices[offset].texid));
        if (_twodVertices[offset].paletteid) {
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        } else {
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        }

        size_t cnt = 0;
        do {
            cnt++;
            if (offset + (6 * cnt) >= _twodVertices.size())
                break;
        } while (_twodVertices[offset + (cnt * 6)].texid == thistex);

        glDrawArrays(GL_TRIANGLES, offset, (6*cnt));
        drawcalls++;

        offset += (6*cnt);
    }

    twodshader.unuse();
    _twodBuffer.unbind();

    _twodVertices.clear();
    SetUIClipRect(savedClipRect);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
}

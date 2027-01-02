#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <map>
#include <vector>

#include <glad/gl.h> // NOLINT: this is not a C system include.
#include <glm/glm.hpp>

#include "Engine/Graphics/FrameLimiter.h"
#include "Engine/Graphics/OutdoorVegetation.h"
#include "BaseRenderer.h"

#include "OpenGLStaticModels.h"

#include "Library/Color/Colorf.h"
#include "Library/Geometry/Vec.h"

#include "OpenGLVertexBuffer.h"
#include "OpenGLShader.h"
#include "OpenGLShaderParams.h"

#include "Utility/Ptr.h"

class PlatformOpenGLContext;

class OpenGLRenderer : public BaseRenderer {
 public:
    OpenGLRenderer(
        std::shared_ptr<GameConfig> config,
        DecalBuilder *decal_builder,
        SpellFxRenderer *spellfx
    );
    virtual ~OpenGLRenderer();

    virtual void Initialize() override;

    virtual RgbaImage ReadScreenPixels() override;
    virtual void ClearTarget() override;
    virtual void Present() override;

    virtual void BeginLines2D() override;
    virtual void EndLines2D() override;
    virtual void RasterLine2D(Pointi a, Pointi b, Color acolor, Color bcolor) override;

    virtual void BeginScene3D() override;
    virtual void BeginPausedScene3D() override;
    virtual void BeginWorldOverlay() override;
    virtual void EndWorldOverlay() override;
    virtual void ClearHudLayers() override;
    virtual void BeginPanelLayer() override;
    virtual void EndPanelLayer() override;
    virtual void DrawPanelImage(const RgbaImage &image, const Recti &srcRect, const Recti &dstRect, Color tint) override;
    virtual void FillPanelRect(const Recti &rect, Color color) override;

    virtual void DrawProjectile(float srcX, float srcY, float a3, float a4,
                                float dstX, float dstY, float a7, float a8,
                                Ptr<GraphicsImage> texture) override;

    virtual TextureRenderId CreateTexture(RgbaImageView image, bool mipmapped) override;
    virtual void DeleteTexture(TextureRenderId id) override;

    virtual void BeginScene2D() override;
    virtual void ScreenFade(Color color, float t) override;

    virtual void SetUIClipRect(const Recti &rect) override;
    virtual void ResetUIClipRect() override;

    using Renderer::DrawQuad2D;
    virtual void DrawQuad2D(Ptr<GraphicsImage> texture, const Recti &srcRect, const Recti &dstRect, Color color) override;
    virtual void DrawImage(Ptr<GraphicsImage>, const Recti &rect, int paletteid = 0, Color colourmask = colorTable.White) override;

    virtual void BlendTextures(int a2, int a3, Ptr<GraphicsImage> a4, Ptr<GraphicsImage> a5, int t,
                               int start_opacity, int end_opacity) override;

    virtual void BeginTextNew(Ptr<GraphicsImage> texture) override;
    virtual void EndTextNew() override;
    virtual void DrawTextNew(const Recti &srcRect, const Recti &dstRect, const TextColors &colors) override;

    virtual void DrawOutdoorBuildings() override;

    virtual void DrawStaticModels() override;

    virtual void DrawOutdoorSky() override;
    virtual void DrawOutdoorTerrain() override;
    virtual void DrawOutdoorCanopy() override;

    virtual RgbaImage MakeViewportScreenshot(const int width, const int height) override;
    virtual RgbaImage MakeFullScreenshot() override;

    virtual void BeginDecals() override;
    virtual void EndDecals() override;
    virtual void DrawDecal(Decal *pDecal, float z_bias) override;

    virtual void DrawIndoorFaces() override;

    virtual void ReleaseTerrain() override;
    virtual void ReleaseBSP() override;

    virtual void DrawTwodVerts() override;
    void DrawBillboards();

    virtual bool Reinitialize(bool firstInit) override;
    virtual bool ReloadShaders() override;

    virtual void flushAndScale() override;
    virtual void swapBuffers() override;

    virtual bool initOverlays() override;
    virtual void shutdownOverlays() override;
    virtual void beginOverlays() override;
    virtual void endOverlays() override;

 protected:
    virtual void DoRenderBillboards_D3D() override;
    virtual void SetVegetationRegion(size_t region, std::span<const VegetationInstance> instances) override;
    virtual void ClearVegetationRegions() override;
    virtual void DrawVegetation(std::span<const VegetationRegionDraw> regions, Ptr<GraphicsImage> atlas) override;

    void DrawIndoorSky(int uFaceID);
    void DrawOutdoorSkyPolygon(int numVertices, Ptr<GraphicsImage> texture, int dimmingLevel);
    void DrawIndoorSkyPolygon(int uNumVertices, Ptr<GraphicsImage> texture, int dimmingLevel);
    void DrawForcePerVerts();

    void SetFogParametersGL();

    void ensurePaletteTexture();

    FrameLimiter _frameLimiter;

    // these are the view and projection matrices for submission to shaders
    glm::mat4 projmat = glm::mat4x4(1);
    glm::mat4 viewmat = glm::mat4x4(1);
    void _set_3d_projection_matrix();
    void _set_3d_modelview_matrix();
    void _set_ortho_projection(bool gameviewport = false);
    void _set_ortho_modelview();

    /**
     * Draws the interface layer over the window.
     *
     * @param targetRect                Destination rectangle in window pixels.
     */
    void drawInterfaceLayer(const Recti &targetRect);

    /**
     * Draws a texture over the window with premultiplied alpha blending.
     *
     * @param texture                   Texture to draw.
     * @param textureSize               Size of the texture in pixels.
     * @param srcRect                   Source rectangle in texture pixels.
     * @param targetRect                Destination rectangle in window pixels.
     */
    void drawTextureLayer(GLuint texture, Sizei textureSize, const Rectf &srcRect, const Recti &targetRect);

    /**
     * Dims the whole window over the already blitted world.
     *
     * @param alpha                     Opacity of the black overlay.
     */
    void drawDarkOverlay(float alpha);

    /**
     * @return                          Size of the interface layer in its own pixels.
     */
    Sizei interfaceLayerSize() const;

    /**
     * @return                          Source rectangle of the classic interface core in interface layer pixels.
     */
    Rectf classicInterfaceSource() const;

    /**
     * @return                          Source rectangle of the logical area shown across the window in interface layer pixels.
     */
    Rectf fullscreenInterfaceSource() const;

    /**
     * @param image                     Image to upload on first use.
     * @return                          GPU texture of the decoded image, cached by image address.
     */
    GLuint panelTexture(const RgbaImage &image);

    /**
     * Draws a textured quad into the panels layer.
     *
     * @param texture                   Texture to draw.
     * @param textureSize               Size of the texture in pixels.
     * @param srcRect                   Source rectangle in texture pixels.
     * @param dstRect                   Destination rectangle in panels layer pixels.
     * @param tint                      Multiplicative color mask.
     */
    void drawPanelQuad(GLuint texture, Sizei textureSize, const Recti &srcRect, const Recti &dstRect, Color tint);

    Recti clipRect;
    bool _sceneTargetActive = false;
    bool _sceneBegunThisFrame = false;
    bool _pausedWorld = false;
    bool _lastFrameSceneBegun = false;
    bool _lastFramePausedWorld = false;
    bool _panelsLayerUsed = false;
    bool _panelLayerActive = false;
    std::map<const RgbaImage *, GLuint> _panelTextures;

    OpenGLShader terrainshader;
    OpenGLShader canopyshader;
    OpenGLShader outbuildshader;
    OpenGLShader bspshader;
    OpenGLShader textshader;
    OpenGLShader lineshader;
    OpenGLShader twodshader;
    OpenGLShader billbshader;
    OpenGLShader vegetationshader;
    OpenGLShader decalshader;
    OpenGLShader forcepershader;

    // static models shader, buffers and textures
    OpenGLStaticModels _staticModels;

    // terrain shader: opaque land and shore tiles, and the blended water surface
    OpenGLVertexBuffer<ShaderVertex> _terrainOpaqueBuffer;
    OpenGLVertexBuffer<TerrainWaterVertex> _terrainWaterBuffer;
    std::vector<ShaderVertex> _terrainVertices;
    GLsizei _terrainOpaqueVertexCount = 0;
    GLsizei _terrainWaterVertexCount = 0;
    float _terrainWaterMinZ = 0.0f;

    // ground detail: splatting, PBR material arrays and projected ground decals
    OpenGLShader grounddecalshader;
    struct GroundTextures {
        GLuint splat = 0;
        GLuint gravel = 0;
        GLuint albedo = 0;
        GLuint normal = 0;
        GLuint decals = 0;
        bool valid = false;
        Vec2f origin;
        Vec2f size;
        float cellUnits = 640.0f;
        std::array<float, 5> tileUnits = {400.0f, 400.0f, 400.0f, 400.0f, 300.0f};
        int decalLayerCount = 0;
    } _ground;
    std::string _groundLoadedMap;
    OpenGLVertexBuffer<GroundDecalVertex> _groundDecalBuffer;
    GLsizei _groundDecalVertexCount = 0;
    void loadGroundDetail(std::string_view mapFileName);
    void releaseGroundDetail();
    void drawGroundDecals(const TerrainUniforms &terrainUniforms);

    // canopy shell shader
    OpenGLVertexBuffer<OutdoorVegetation::CanopyVertex> _canopyBuffer;
    uint64_t _canopyRevision = 0;
    // all terrain textures are square
    GLuint terraintextures[8]{};
    unsigned int numterraintexloaded[8]{};
    unsigned int terraintexturesizes[8]{};
    std::map<std::string, int> terraintexmap;

    // outside building shader
    std::array<OpenGLVertexBuffer<ShaderVertex>, 16> _outbuildBuffers;
    std::array<std::vector<ShaderVertex>, 16> _outbuildVertices;
    GLuint outbuildtextures[16]{};
    unsigned int numoutbuildtexloaded[16]{};
    unsigned int outbuildtexturewidths[16]{};
    unsigned int outbuildtextureheights[16]{};
    std::map<std::string, int> outbuildtexmap;

    // indoors bsp shader
    std::array<OpenGLVertexBuffer<ShaderVertex>, 16> _bspBuffers;
    std::array<std::vector<ShaderVertex>, 16> _bspVertices;
    GLuint bsptextures[16]{};
    unsigned int bsptexloaded[16]{};
    unsigned int bsptexturewidths[16]{};
    unsigned int bsptextureheights[16]{};
    std::map<std::string, int> bsptexmap;

    // TODO(captainurist): reserve the buffers here, then adjust the flush checks to use reserved size?

    // line shader
    OpenGLVertexBuffer<LineVertex> _lineBuffer;
    std::vector<LineVertex> _lineVertices;

    // forced perspective shader
    OpenGLVertexBuffer<ForcePerVertex> _forcePerBuffer;
    std::vector<ForcePerVertex> _forcePerVertices;

    // two d shader
    OpenGLVertexBuffer<TwoDVertex> _twodBuffer;
    std::vector<TwoDVertex> _twodVertices;

    // text shader
    OpenGLVertexBuffer<TextVertex> _textBuffer;
    std::vector<TextVertex> _textVertices;
    GLuint _textTexture{};
    Sizei _textAtlasSize;

    // billboards shader
    OpenGLVertexBuffer<BillboardVertex> _billboardBuffer;
    std::vector<BillboardVertex> _billboardVertices;
    GLuint paltex2D{};

    // vegetation regions
    struct VegetationRegionBuffer {
        GLuint vao = 0;
        GLuint vbo = 0;
        GLsizei instanceCount = 0;
    };
    std::vector<VegetationRegionBuffer> _vegetationRegions;
    GLuint _vegetationQuadBuffer = 0;
    GLuint _vegetationLightsTexture = 0;
    void releaseVegetationRegions();

    // decal shader
    OpenGLVertexBuffer<DecalVertex> _decalBuffer;
    std::vector<DecalVertex> _decalVertices;

    FogUniforms fog;

    float gamma = 0;

    std::vector<GLuint> _texturesForDeletion;
};



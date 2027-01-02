#pragma once

#include <array>
#include <cstddef>
#include <memory>
#include <span>

#include "Library/Image/Image.h"
#include "Library/Color/Color.h"
#include "Library/Color/ColorTable.h"
#include "Library/Geometry/Rect.h"
#include "Engine/HitMap.h"
#include "Utility/Ptr.h"

#include "TextureRenderId.h"
#include "Engine/Graphics/ParticleEngine.h"
#include "Engine/Graphics/RenderEntities.h"

class GraphicsImage;
class GameConfig;
class GroundDetailSource;
class StaticModelSource;
struct DecalBuilder;
struct SpellFxRenderer;
struct SpellFX_Billboard;
struct Decal;
struct nk_context;

/**
 * Colors for the up to four color channels of a font texture. Unused channels default to transparent black.
 *
 * @see Renderer::DrawTextNew
 */
struct TextColors : std::array<Color, 4> {
    TextColors() = default;
    TextColors(Color color0, Color color1 = Color(), Color color2 = Color(), Color color3 = Color()) // NOLINT: implicit conversion is intended.
        : std::array<Color, 4>({{color0, color1, color2, color3}}) {}
};

/**
 * One plant stored in a vegetation region buffer.
 */
struct VegetationInstance {
    Vec3f pos;
    float halfWidth = 0.0f; // Sprite half width in pixels, negative when the sprite is mirrored.
    float height = 0.0f; // Sprite height in pixels.
    float scale = 0.0f; // World units per sprite pixel.
    Vec2f atlasOrigin;
    Vec2f atlasSize;
    float paletteId = 0.0f;
};

/**
 * Vegetation region to draw in the current frame.
 */
struct VegetationRegionDraw {
    size_t region = 0;
    size_t instanceCount = 0;
};

class Renderer {
 public:
    Renderer(
        std::shared_ptr<GameConfig> config,
        DecalBuilder *decal_builder,
        SpellFxRenderer *spellfx
    );
    virtual ~Renderer();

    virtual void Initialize() = 0;

    /**
     * @param source                    Static models hook, or null when mods are off.
     */
    void setStaticModelSource(StaticModelSource *source);

    /**
     * @param source                    Ground detail hook, or null when mods are off.
     */
    void setGroundDetailSource(GroundDetailSource *source);

    virtual RgbaImage ReadScreenPixels() = 0;
    virtual void ClearTarget() = 0;
    virtual void Present() = 0;

    virtual void BeginLines2D() = 0;
    virtual void EndLines2D() = 0;
    virtual void RasterLine2D(Pointi a, Pointi b, Color acolor, Color bcolor) = 0;

    void RasterLine2D(Pointi a, Pointi b, Color color) {
        RasterLine2D(a, b, color, color);
    }

    virtual void BeginScene3D() = 0;

    /**
     * Starts a 3D scene pass that keeps the last world frame dimmed, for screens that pause the world.
     */
    virtual void BeginPausedScene3D() = 0;

    /**
     * Switches 2D drawing to the scene layer in logical coordinates, so overlays like weather are drawn over the
     * world and under panels and interface.
     */
    virtual void BeginWorldOverlay() = 0;

    /**
     * Flushes 2D geometry queued after BeginWorldOverlay into the scene layer.
     */
    virtual void EndWorldOverlay() = 0;

    virtual void MakeParticleBillboardAndPush(const Particle& p) = 0;

    virtual void BillboardSphereSpellFX(SpellFX_Billboard *a1, Color diffuse) = 0;
    virtual void TransformBillboards() = 0;
    virtual bool AddBillboardIfVisible(Ptr<GraphicsImage> sprite, int palette, const Vec3f& pos, const Vec2f& scale, BillboardFlags flags, Pid id, int sector = 0) = 0;

    /**
     * Adds a scenery billboard straight to the 5000 billboard slots, without a Pid and without taking one of the 500
     * entity slots. The billboard is not clickable.
     *
     * @param sprite                    Sprite that sets the size and the default texture.
     * @param palette                   Sprite palette.
     * @param pos                       World position of the middle of the sprite's lower edge.
     * @param scale                     World units per pixel of the sprite.
     * @param flags                     Billboard flags.
     * @param texture                   Texture to draw instead of `sprite`, or null to draw `sprite`.
     * @param textureRect               Region of `texture` to draw, normalized to the range 0 to 1.
     * @return                          Whether the billboard was added.
     */
    virtual bool AddSceneryBillboard(Ptr<GraphicsImage> sprite, int palette, const Vec3f &pos, const Vec2f &scale,
                                     BillboardFlags flags, Ptr<GraphicsImage> texture = nullptr,
                                     const Rectf &textureRect = Rectf(0.0f, 0.0f, 1.0f, 1.0f)) = 0;

    /**
     * Replaces one vegetation region buffer with the given plants.
     *
     * @param region                    Region index.
     * @param instances                 Plants of the region, in draw order.
     */
    virtual void SetVegetationRegion(size_t region, std::span<const VegetationInstance> instances) = 0;

    /**
     * Releases all vegetation region buffers.
     */
    virtual void ClearVegetationRegions() = 0;

    virtual void DrawProjectile(float srcX, float srcY, float a3, float a4,
                                float dstX, float dstY, float a7, float a8,
                                Ptr<GraphicsImage> texture) = 0;

    virtual TextureRenderId CreateTexture(RgbaImageView image, bool mipmapped = false) = 0;
    virtual void DeleteTexture(TextureRenderId id) = 0;

    virtual void BeginScene2D() = 0;
    virtual void ScreenFade(Color color, float t) = 0;

    virtual void SetUIClipRect(const Recti &rect) = 0;
    virtual void ResetUIClipRect() = 0;

    /**
     * Core 2D quad drawing function. All other 2D texture drawing functions (except `DrawImage`) delegate to this one.
     *
     * @param texture                   The texture to draw.
     * @param srcRect                   Source rectangle in texture pixel coordinates.
     * @param dstRect                   Destination rectangle in screen pixels.
     * @param color                     Multiplicative color mask applied to the texture. Use `colorTable.White` for no
     *                                  tinting. RGB components scale the texture colors, alpha controls transparency.
     */
    virtual void DrawQuad2D(Ptr<GraphicsImage> texture, const Recti &srcRect, const Recti &dstRect, Color color = colorTable.White) = 0;
    void DrawQuad2D(Ptr<GraphicsImage> texture, const Recti &srcRect, Pointi dstPoint, Color color = colorTable.White);
    void DrawQuad2D(Ptr<GraphicsImage> texture, Pointi dstPoint, Color color = colorTable.White);

    void FillRect(const Recti &rect, Color color);

    // TODO(captainurist): DrawImage uses palette, should be refactored to use a separate palette shader.
    virtual void DrawImage(Ptr<GraphicsImage>, const Recti &rect, int paletteid = 0, Color colourmask32 = colorTable.White) = 0;

    virtual void BlendTextures(int a2, int a3, Ptr<GraphicsImage> a4, Ptr<GraphicsImage> a5, int t, int start_opacity, int end_opacity) = 0;

    virtual void BeginTextNew(Ptr<GraphicsImage> texture) = 0;
    virtual void EndTextNew() = 0;
    virtual void DrawTextNew(const Recti &srcRect, const Recti &dstRect, const TextColors &colors) = 0;

    virtual void DrawOutdoorBuildings() = 0;

    virtual void DrawStaticModels() = 0;

    virtual void DrawOutdoorSky() = 0;

    virtual void DrawOutdoorTerrain() = 0;

    virtual void DrawOutdoorCanopy() = 0;

    /**
     * Takes a screenshot of the game viewport, w/o the UI elements.
     *
     * @param width                         Required width
     * @param height                        Required height.
     * @return                              Taken screenshot image.
     */
    virtual RgbaImage MakeViewportScreenshot(int width, int height) = 0;

    virtual RgbaImage MakeFullScreenshot() = 0;

    virtual void BeginDecals() = 0;
    virtual void EndDecals() = 0;
    virtual void DrawDecal(Decal *pDecal, float z_bias) = 0;

    virtual void DrawIndoorFaces() = 0;

    virtual void ReleaseTerrain() = 0;
    virtual void ReleaseBSP() = 0;

    virtual void DrawTwodVerts() = 0;

    virtual Sizei GetRenderDimensions() = 0;
    virtual Sizei GetPresentDimensions() = 0;
    virtual Pointi MapToRender(Pointi position) = 0;
    virtual Pointi MapToPresent(Pointi position) = 0;

    virtual bool isFullscreenHud() const = 0;

    /**
     * @return                          Logical area shown across the window, with the classic interface core at
     *                                  0..GetRenderDimensions() inside it.
     */
    virtual Recti logicalRect() const = 0;

    /**
     * Clears the panels and interface layers to transparent.
     */
    virtual void ClearHudLayers() = 0;

    /**
     * Redirects subsequent panel draws to the panels layer. Does nothing when the panels layer is not available.
     */
    virtual void BeginPanelLayer() = 0;

    /**
     * Restores interface layer drawing after BeginPanelLayer().
     */
    virtual void EndPanelLayer() = 0;

    /**
     * Draws a decoded image into the panels layer, in panels layer pixels.
     *
     * @param image                     Image to draw.
     * @param srcRect                   Source rectangle in image pixels.
     * @param dstRect                   Destination rectangle in panels layer pixels.
     * @param tint                      Multiplicative color mask, white for no tint.
     */
    virtual void DrawPanelImage(const RgbaImage &image, const Recti &srcRect, const Recti &dstRect, Color tint) = 0;

    /**
     * Fills a rectangle of the panels layer with a solid color.
     *
     * @param rect                      Rectangle in panels layer pixels.
     * @param color                     Fill color, alpha included.
     */
    virtual void FillPanelRect(const Recti &rect, Color color) = 0;

    virtual bool Reinitialize(bool firstInit = false) = 0;
    virtual bool ReloadShaders() = 0;
    virtual void DoRenderBillboards_D3D() = 0;

    /**
     * Draws the given vegetation regions in their own pass, nearest first, discarding empty pixels and writing depth.
     * Common billboards drawn afterwards test against this depth.
     *
     * @param regions                   Regions to draw, in draw order.
     * @param atlas                     Atlas texture that holds the sprites of all regions.
     */
    virtual void DrawVegetation(std::span<const VegetationRegionDraw> regions, Ptr<GraphicsImage> atlas) = 0;

    virtual void flushAndScale() = 0;
    virtual void swapBuffers() = 0;

    virtual bool initOverlays() = 0;
    virtual void shutdownOverlays() = 0;
    virtual void beginOverlays() = 0;
    virtual void endOverlays() = 0;

    std::shared_ptr<GameConfig> config = nullptr;

    static constexpr int MAX_BILLBOARDS_D3D = 6100;
    RenderBillboardD3D pBillboardRenderListD3D[MAX_BILLBOARDS_D3D];
    std::array<RenderBillboardD3D*, MAX_BILLBOARDS_D3D> pSortedBillboardRenderListD3D;
    unsigned int numBillboardsD3D = 0; // TODO(captainurist): this is not properly cleared if BeginScene3D is not called,
                                       //                     resulting in dangling textures in pBillboardRenderListD3D.

    int drawcalls = 0;

    /**
     * @returns                         1x1 white texture for solid color fills. Initialized lazily on first use.
     */
    const std::unique_ptr<GraphicsImage> &solidFillTexture();

 protected:
    void releaseSolidFillTexture();

    DecalBuilder *decal_builder = nullptr;
    SpellFxRenderer *spell_fx_renderer = nullptr;
    StaticModelSource *staticModelSource = nullptr;
    GroundDetailSource *groundDetailSource = nullptr;

 private:
    std::unique_ptr<GraphicsImage> _solidFillTexture;
};

extern Renderer *render;

extern std::array<RenderBillboard, 500> pBillboardRenderList;
extern int uNumBillboardsToDraw;

struct SkyBillboardStruct {
    void CalcSkyFrustumVec(int a2, int a3, int a4, int a5, int a6, int a7);

    float field_0_party_dir_x = 0; // cam view transform
    float field_4_party_dir_y = 0;
    float field_8_party_dir_z = 0;
    float CamVecLeft_Y = 0;
    float CamVecLeft_X = 0;
    float CamVecLeft_Z = 0;
    float CamVecFront_Y = 0;
    float CamVecFront_X = 0;
    float CamVecFront_Z = 0;
    float CamLeftDot = 0;
    float CamFrontDot = 0;
};

extern SkyBillboardStruct SkyBillboard;

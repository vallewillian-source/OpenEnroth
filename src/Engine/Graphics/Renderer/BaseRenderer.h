#pragma once

#include <memory>
#include <string>
#include <vector>

#include "FrameLayout.h"
#include "Renderer.h"

#include "Utility/Ptr.h"

class BaseRenderer : public Renderer {
 public:
    inline BaseRenderer(
        std::shared_ptr<GameConfig> config,
        DecalBuilder *decal_builder,
        SpellFxRenderer *spellfx
    ) : Renderer(config, decal_builder, spellfx) {
    }

    virtual void Initialize() override;

    virtual void BeginScene3D() override;
    virtual void BeginPausedScene3D() override;
    virtual void BeginWorldOverlay() override;
    virtual void EndWorldOverlay() override;

    virtual void TransformBillboards() override;
    virtual bool AddBillboardIfVisible(Ptr<GraphicsImage> sprite, int palette, const Vec3f& pos, const Vec2f& scale, BillboardFlags flags, Pid id, int sector = 0) override;
    virtual bool AddSceneryBillboard(Ptr<GraphicsImage> sprite, int palette, const Vec3f &pos, const Vec2f &scale,
                                     BillboardFlags flags, Ptr<GraphicsImage> texture, const Rectf &textureRect) override;
    virtual bool AddVegetationBillboard(Ptr<GraphicsImage> sprite, int palette, const Vec3f &pos, const Vec2f &scale,
                                        BillboardFlags flags, Ptr<GraphicsImage> texture, const Rectf &textureRect) override;

    virtual void MakeParticleBillboardAndPush(const Particle& p) override;

    virtual void BillboardSphereSpellFX(SpellFX_Billboard *a1, Color diffuse) override;

    virtual bool Reinitialize(bool firstInit) override;
    virtual void DoRenderBillboards_D3D() override;
    virtual void DrawVegetation() override;

    virtual Sizei GetRenderDimensions() override;
    virtual Sizei GetPresentDimensions() override;
    virtual Pointi MapToRender(Pointi position) override;
    virtual Pointi MapToPresent(Pointi position) override;
    virtual bool isFullscreenHud() const override;
    virtual Recti logicalRect() const override;
    virtual void ClearHudLayers() override;
    virtual void BeginPanelLayer() override;
    virtual void EndPanelLayer() override;
    virtual void DrawPanelImage(const RgbaImage &image, const Recti &srcRect, const Recti &dstRect, Color tint) override;
    virtual void FillPanelRect(const Recti &rect, Color color) override;

 protected:
    RenderBillboardD3D *nextBillboard();
    void SortBillboards();
    RenderBillboardD3D *TransformBillboard(const RenderBillboard *pBillboard, int parent);

    /**
     * Fills the geometry and appearance of a billboard from a projected sprite.
     *
     * @param billboard                 Billboard to fill.
     * @param pBillboard                Projected sprite.
     * @param parent                    Index of the parent billboard, or -1.
     */
    void fillBillboard(RenderBillboardD3D *billboard, const RenderBillboard *pBillboard, int parent);

 protected:
    Sizei outputRender = {0, 0};
    Sizei outputPresent = {0, 0};
    FrameLayout frameLayout;
    std::vector<RenderBillboardD3D> _vegetationBillboards;

 private:
    void updateRenderDimensions();
};

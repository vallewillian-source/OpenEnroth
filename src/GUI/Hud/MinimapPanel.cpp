#include "MinimapPanel.h"

#include "Library/Logger/Logger.h"

using enum HudPiece;

MinimapPanel::MinimapPanel(HudSkin &skin) : _skin(skin) {}

void MinimapPanel::draw(const HudLayout &layout, const MinimapPanelView &view, HudDrawTarget &target) {
    if (!_warnedMissingSkin && !_skin.source()) {
        MM_WARNING("HUD skin is disabled, so the minimap panel uses fallback shapes.");
        _warnedMissingSkin = true;
    }

    const HudPieceRects panel = layout.panel(HudPanel::HUD_PANEL_MINIMAP);
    if (panel.art.isEmpty())
        return;

    HudPainter painter(_skin, target);
    painter.drawNineSlice(HUD_PIECE_BIB_PAINEL, panel.art, layout.scale());

    const HudPieceRects viewport = layout.minimapViewport();
    if (view.minimap && !viewport.art.isEmpty()) {
        target.drawImage(*view.minimap, Recti(0, 0, view.minimap->width(), view.minimap->height()), viewport.art,
                         Color(255, 255, 255));
    }

    const HudPieceRects compass = layout.minimapCompass();
    if (view.compass && !view.compassSrc.isEmpty() && !compass.art.isEmpty()) {
        target.drawImage(*view.compass, view.compassSrc, compass.art, Color(255, 255, 255));
    }

    const Color highlightTint(255, 240, 200);
    const HudPieceRects zoomIn = layout.minimapZoomIn();
    if (view.zoomIn && !zoomIn.art.isEmpty()) {
        target.drawImage(*view.zoomIn, Recti(0, 0, view.zoomIn->width(), view.zoomIn->height()), zoomIn.art,
                         view.zoomInHighlighted ? highlightTint : Color(255, 255, 255));
    }
    const HudPieceRects zoomOut = layout.minimapZoomOut();
    if (view.zoomOut && !zoomOut.art.isEmpty()) {
        target.drawImage(*view.zoomOut, Recti(0, 0, view.zoomOut->width(), view.zoomOut->height()), zoomOut.art,
                         view.zoomOutHighlighted ? highlightTint : Color(255, 255, 255));
    }
}

MinimapHit MinimapPanel::hitTest(const HudLayout &layout, Pointi logical) {
    const HudPieceRects panel = layout.panel(HudPanel::HUD_PANEL_MINIMAP);
    if (panel.logical.isEmpty() || !panel.logical.contains(logical))
        return {};

    const HudPieceRects zoomIn = layout.minimapZoomIn();
    if (!zoomIn.logical.isEmpty() && zoomIn.logical.contains(logical))
        return {MinimapHitKind::MINIMAP_HIT_ZOOM_IN};

    const HudPieceRects zoomOut = layout.minimapZoomOut();
    if (!zoomOut.logical.isEmpty() && zoomOut.logical.contains(logical))
        return {MinimapHitKind::MINIMAP_HIT_ZOOM_OUT};

    const HudPieceRects viewport = layout.minimapViewport();
    if (!viewport.logical.isEmpty() && viewport.logical.contains(logical))
        return {MinimapHitKind::MINIMAP_HIT_VIEWPORT};

    return {MinimapHitKind::MINIMAP_HIT_PANEL};
}

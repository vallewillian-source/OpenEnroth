#include "HudLayout.h"

#include <algorithm>
#include <cmath>

using enum HudInternalScreen;
using enum HudPanel;

static constexpr int referenceWidth = 1920;
static constexpr int referenceHeight = 1080;
static constexpr int classicWidth = 640;
static constexpr int classicHeight = 480;

static constexpr int rightMargin = 24;
static constexpr int statusSlotWidth = 184;
static constexpr int statusSlotHeight = 200;
static constexpr int statusY = 864;
static constexpr int statusPortraitOffsetX = 33;
static constexpr int statusPortraitOffsetY = 21;
static constexpr int statusPortraitWidth = 118;
static constexpr int statusPortraitHeight = 158;

static constexpr int followerWidth = 174;
static constexpr int followerMargin = 16;
static constexpr int followerFrameWidth = 142;
static constexpr int followerFrameHeight = 162;
static constexpr int followerFrameStep = 170;
static constexpr int followerPortraitOffsetX = 8;
static constexpr int followerPortraitOffsetY = 8;
static constexpr int followerPortraitWidth = 126;
static constexpr int followerPortraitHeight = 146;
static constexpr int followerArrowWidth = 68;
static constexpr int followerArrowHeight = 28;
static constexpr int followerArrowStep = 74;
static constexpr int followerGap = 8;
static constexpr int followerReferenceBottom = 804;

static constexpr int libraryX = 1648;
static constexpr int libraryY = 820;
static constexpr int libraryWidth = 248;
static constexpr int libraryHeight = 236;
static constexpr int libraryMargin = 16;
static constexpr int libraryBookCount = 5;
static constexpr int libraryBookWidth = 40;
static constexpr int libraryBookHeight = 112;
static constexpr int libraryBookStep = 44;
static constexpr int libraryBookOverlayOffset = 6;
static constexpr int libraryBookOverlayWidth = 52;
static constexpr int libraryBookOverlayHeight = 124;
static constexpr int libraryShelfY = 128;
static constexpr int libraryShelfWidth = 216;
static constexpr int libraryShelfHeight = 10;
static constexpr int libraryRowY = 148;
static constexpr int libraryIconSize = 24;
static constexpr int libraryValueOffsetX = 30;
static constexpr int libraryValueOffsetY = 0;
static constexpr int libraryValueWidth = 74;
static constexpr int libraryValueHeight = 24;
static constexpr int libraryGoldOffsetX = 128;
static constexpr int libraryActionCount = 4;
static constexpr int libraryActionY = 180;
static constexpr int libraryActionWidth = 48;
static constexpr int libraryActionHeight = 40;
static constexpr int libraryActionStep = 56;
static constexpr int libraryActionIconOffsetX = 8;
static constexpr int libraryActionIconOffsetY = 4;
static constexpr int libraryActionIconSize = 32;

static constexpr int minimapX = 1556;
static constexpr int minimapY = 24;
static constexpr int minimapWidth = 340;
static constexpr int minimapHeight = 319;
static constexpr int minimapMargin = 16;
// 137x117 logical units at 2.25 art pixels per logical unit in the 1920x1080 reference.
static constexpr int minimapViewportWidth = 308;
static constexpr int minimapViewportHeight = 263;
static constexpr int minimapButtonY = minimapMargin + minimapViewportHeight + 8;
static constexpr int minimapButtonWidth = 34;
static constexpr int minimapButtonHeight = 24;
static constexpr int minimapButtonGap = 8;

static constexpr int partyEffectX = 24;
static constexpr int partyEffectY = 24;
static constexpr int partyEffectSize = 40;
static constexpr int partyEffectStep = 48;
static constexpr int partyEffectMaxCount = 18;

static constexpr int statusTextLineHeight = 36;
static constexpr int statusTextLineGap = 6;

static Recti scaledRect(float x1, float y1, float x2, float y2) {
    const int left = static_cast<int>(std::lround(x1));
    const int top = static_cast<int>(std::lround(y1));
    const int right = static_cast<int>(std::lround(x2));
    const int bottom = static_cast<int>(std::lround(y2));
    return Recti(left, top, right - left, bottom - top);
}

static Recti panelReference(HudPanel panel, int memberCount, int followerCount) {
    switch (panel) {
    case HUD_PANEL_STATUS:
        if (memberCount <= 0)
            return {};
        {
            const int width = memberCount * statusSlotWidth;
            return Recti((referenceWidth - width) / 2, statusY, width, statusSlotHeight);
        }
    case HUD_PANEL_FOLLOWERS:
        if (followerCount <= 0)
            return {};
        {
            // The column keeps a 16 px inner margin, 8 px between frames, 8 px before the arrows and 28 px of arrows.
            // One portrait is one 170 px row shorter and stays anchored to the same 804 px bottom edge, which keeps
            // the 16 px gap above the library.
            const int height = followerMargin + followerCount * followerFrameHeight +
                (followerCount - 1) * followerGap + followerGap + followerArrowHeight + followerMargin;
            return Recti(referenceWidth - rightMargin - followerWidth, followerReferenceBottom - height,
                         followerWidth, height);
        }
    case HUD_PANEL_LIBRARY:
        return Recti(libraryX, libraryY, libraryWidth, libraryHeight);
    case HUD_PANEL_MINIMAP:
        return Recti(minimapX, minimapY, minimapWidth, minimapHeight);
    default:
        return {};
    }
}

HudLayout::HudLayout(const HudLayoutInput &input) : _input(input) {
    _input.partyMemberCount = std::clamp(_input.partyMemberCount, 0, 5);
    _input.followerCount = std::max(_input.followerCount, 0);
    _followerPortraitCount = std::min(_input.followerCount, 2);

    if (_input.windowSize.w <= 0 || _input.windowSize.h <= 0) {
        _scale = 0.0f;
        return;
    }

    const float baseScale = static_cast<float>(_input.windowSize.h) / referenceHeight;

    // The status panel is centered and 184 px wide per member, so its right edge sits (members * 92) * scale from the
    // window center. The right column is right aligned with a 24 px margin and its leftmost panel is the library,
    // whose left edge sits (24 + 248) * scale from the right window edge. Both touch when windowWidth / 2 equals
    // (members * 92 + 272) * scale. Capping the scale there keeps the gap open. The cap is windowWidth / 1464 with
    // five members and windowWidth / 1280 with four.
    const int membersForScale = std::max(_input.partyMemberCount, 1);
    const float shrinkScale = static_cast<float>(_input.windowSize.w) /
        (2.0f * (membersForScale * (statusSlotWidth / 2.0f) + rightMargin + libraryWidth));
    _scale = std::min(baseScale, shrinkScale);
}

float HudLayout::scale() const {
    return _scale;
}

const HudLayoutInput &HudLayout::input() const {
    return _input;
}

int HudLayout::followerPortraitCount() const {
    return _followerPortraitCount;
}

HudPieceRects HudLayout::panel(HudPanel panel) const {
    const Recti reference = panelReference(panel, _input.partyMemberCount, _followerPortraitCount);
    if (reference.isEmpty())
        return {};

    HudPieceRects rects = rectFromReference(reference, panel != HUD_PANEL_STATUS);
    if (!isPanelShown(panel, rects.art))
        return {};
    return rects;
}

bool HudLayout::isPanelShown(HudPanel panel) const {
    const Recti reference = panelReference(panel, _input.partyMemberCount, _followerPortraitCount);
    if (reference.isEmpty())
        return false;

    const HudPieceRects rects = rectFromReference(reference, panel != HUD_PANEL_STATUS);
    return isPanelShown(panel, rects.art);
}

HudPieceRects HudLayout::statusSlot(int index) const {
    if (index < 0 || index >= _input.partyMemberCount)
        return {};

    const Recti panelRef = panelReference(HUD_PANEL_STATUS, _input.partyMemberCount, _followerPortraitCount);
    if (panelRef.isEmpty())
        return {};

    const Recti reference(panelRef.x + index * statusSlotWidth, panelRef.y, statusSlotWidth, statusSlotHeight);
    HudPieceRects rects = rectFromReference(reference, false);
    if (!isPanelShown(HUD_PANEL_STATUS, rects.art))
        return {};
    return rects;
}

HudPieceRects HudLayout::statusPortrait(int index) const {
    const HudPieceRects slot = statusSlot(index);
    if (slot.reference.isEmpty())
        return {};

    const Recti reference(slot.reference.x + statusPortraitOffsetX, slot.reference.y + statusPortraitOffsetY,
                          statusPortraitWidth, statusPortraitHeight);
    HudPieceRects rects = rectFromReference(reference, false);
    if (!isPanelShown(HUD_PANEL_STATUS, rects.art))
        return {};
    return rects;
}

HudPieceRects HudLayout::followerFrame(int index) const {
    if (index < 0 || index >= _followerPortraitCount)
        return {};

    const Recti panelRef = panelReference(HUD_PANEL_FOLLOWERS, _input.partyMemberCount, _followerPortraitCount);
    if (panelRef.isEmpty())
        return {};

    const Recti reference(panelRef.x + followerMargin, panelRef.y + followerMargin + index * followerFrameStep,
                          followerFrameWidth, followerFrameHeight);
    HudPieceRects rects = rectFromReference(reference, true);
    if (!isPanelShown(HUD_PANEL_FOLLOWERS, rects.art))
        return {};
    return rects;
}

HudPieceRects HudLayout::followerPortrait(int index) const {
    const HudPieceRects frame = followerFrame(index);
    if (frame.reference.isEmpty())
        return {};

    const Recti reference(frame.reference.x + followerPortraitOffsetX, frame.reference.y + followerPortraitOffsetY,
                          followerPortraitWidth, followerPortraitHeight);
    HudPieceRects rects = rectFromReference(reference, true);
    if (!isPanelShown(HUD_PANEL_FOLLOWERS, rects.art))
        return {};
    return rects;
}

HudPieceRects HudLayout::followerArrowUp() const {
    return followerArrowAt(0);
}

HudPieceRects HudLayout::followerArrowDown() const {
    return followerArrowAt(1);
}

HudPieceRects HudLayout::libraryShelf() const {
    return panelSubRect(HUD_PANEL_LIBRARY, Recti(libraryMargin, libraryShelfY, libraryShelfWidth, libraryShelfHeight));
}

HudPieceRects HudLayout::libraryBook(int index) const {
    if (index < 0 || index >= libraryBookCount)
        return {};
    return panelSubRect(HUD_PANEL_LIBRARY,
                        Recti(libraryMargin + index * libraryBookStep, libraryMargin, libraryBookWidth, libraryBookHeight));
}

HudPieceRects HudLayout::libraryBookOverlay(int index) const {
    if (index < 0 || index >= libraryBookCount)
        return {};
    return panelSubRect(HUD_PANEL_LIBRARY,
                        Recti(libraryMargin + index * libraryBookStep - libraryBookOverlayOffset,
                              libraryMargin - libraryBookOverlayOffset,
                              libraryBookOverlayWidth, libraryBookOverlayHeight));
}

HudPieceRects HudLayout::libraryFood() const {
    return panelSubRect(HUD_PANEL_LIBRARY, Recti(libraryMargin, libraryRowY, libraryIconSize, libraryIconSize));
}

HudPieceRects HudLayout::libraryFoodValue() const {
    return panelSubRect(HUD_PANEL_LIBRARY,
                        Recti(libraryMargin + libraryValueOffsetX, libraryRowY + libraryValueOffsetY,
                              libraryValueWidth, libraryValueHeight));
}

HudPieceRects HudLayout::libraryGold() const {
    return panelSubRect(HUD_PANEL_LIBRARY,
                        Recti(libraryGoldOffsetX, libraryRowY, libraryIconSize, libraryIconSize));
}

HudPieceRects HudLayout::libraryGoldValue() const {
    return panelSubRect(HUD_PANEL_LIBRARY,
                        Recti(libraryGoldOffsetX + libraryValueOffsetX, libraryRowY + libraryValueOffsetY,
                              libraryValueWidth, libraryValueHeight));
}

HudPieceRects HudLayout::libraryAction(int index) const {
    if (index < 0 || index >= libraryActionCount)
        return {};
    return panelSubRect(HUD_PANEL_LIBRARY,
                        Recti(libraryMargin + index * libraryActionStep, libraryActionY,
                              libraryActionWidth, libraryActionHeight));
}

HudPieceRects HudLayout::libraryActionIcon(int index) const {
    if (index < 0 || index >= libraryActionCount)
        return {};
    return panelSubRect(HUD_PANEL_LIBRARY,
                        Recti(libraryMargin + index * libraryActionStep + libraryActionIconOffsetX,
                              libraryActionY + libraryActionIconOffsetY,
                              libraryActionIconSize, libraryActionIconSize));
}

HudPieceRects HudLayout::minimapViewport() const {
    return panelSubRect(HUD_PANEL_MINIMAP,
                        Recti(minimapMargin, minimapMargin, minimapViewportWidth, minimapViewportHeight));
}

HudPieceRects HudLayout::minimapZoomIn() const {
    return panelSubRect(HUD_PANEL_MINIMAP,
                        Recti(minimapMargin, minimapButtonY, minimapButtonWidth, minimapButtonHeight));
}

HudPieceRects HudLayout::minimapZoomOut() const {
    return panelSubRect(HUD_PANEL_MINIMAP,
                        Recti(minimapMargin + minimapButtonWidth + minimapButtonGap, minimapButtonY,
                              minimapButtonWidth, minimapButtonHeight));
}

HudPieceRects HudLayout::minimapCompass() const {
    const int x = minimapMargin + 2 * minimapButtonWidth + 2 * minimapButtonGap;
    return panelSubRect(HUD_PANEL_MINIMAP,
                        Recti(x, minimapButtonY, minimapViewportWidth - (x - minimapMargin), minimapButtonHeight));
}

HudPieceRects HudLayout::partyEffectSlot(int index) const {
    if (index < 0 || index >= partyEffectMaxCount)
        return {};

    const Recti reference(partyEffectX + index * partyEffectStep, partyEffectY, partyEffectSize, partyEffectSize);
    return rectFromReference(reference, false);
}

HudPieceRects HudLayout::statusTextLine() const {
    const HudPieceRects status = panel(HUD_PANEL_STATUS);
    if (status.reference.isEmpty())
        return {};

    const Recti reference(status.reference.x, status.reference.y - statusTextLineHeight - statusTextLineGap,
                          status.reference.w, statusTextLineHeight);
    return rectFromReference(reference, false);
}

Recti HudLayout::toLogical(const Recti &art) const {
    if (art.isEmpty() || _input.windowSize.w <= 0 || _input.windowSize.h <= 0)
        return {};

    const float ratio = std::min(static_cast<float>(_input.windowSize.w) / classicWidth,
                                 static_cast<float>(_input.windowSize.h) / classicHeight);
    const float logicalWidth = std::max(static_cast<float>(classicWidth), _input.windowSize.w / ratio);
    const float offsetX = (logicalWidth - classicWidth) / 2.0f;
    const float presentY = (_input.windowSize.h - classicHeight * ratio) / 2.0f;

    const float x1 = art.x / ratio - offsetX;
    const float y1 = (art.y - presentY) / ratio;
    const float x2 = (art.x + art.w) / ratio - offsetX;
    const float y2 = (art.y + art.h - presentY) / ratio;

    const int left = static_cast<int>(std::lround(x1));
    const int top = static_cast<int>(std::lround(y1));
    const int right = static_cast<int>(std::lround(x2));
    const int bottom = static_cast<int>(std::lround(y2));
    return Recti(left, top, right - left, bottom - top);
}

Recti HudLayout::classicCore() const {
    if (_input.windowSize.w <= 0 || _input.windowSize.h <= 0)
        return {};

    const float ratio = std::min(static_cast<float>(_input.windowSize.w) / classicWidth,
                                 static_cast<float>(_input.windowSize.h) / classicHeight);
    const int width = static_cast<int>(std::lround(classicWidth * ratio));
    const int height = static_cast<int>(std::lround(classicHeight * ratio));
    return Recti((_input.windowSize.w - width) / 2, (_input.windowSize.h - height) / 2, width, height);
}

HudPieceRects HudLayout::rectFromReference(const Recti &reference, bool rightAligned) const {
    if (reference.isEmpty() || _scale <= 0.0f)
        return {};

    const float s = _scale;
    float x1 = 0.0f;
    float x2 = 0.0f;
    if (rightAligned) {
        x1 = static_cast<float>(_input.windowSize.w) - (referenceWidth - reference.x) * s;
        x2 = static_cast<float>(_input.windowSize.w) - (referenceWidth - (reference.x + reference.w)) * s;
    } else {
        const float center = static_cast<float>(_input.windowSize.w) / 2.0f;
        x1 = center + (reference.x - referenceWidth / 2.0f) * s;
        x2 = center + (reference.x + reference.w - referenceWidth / 2.0f) * s;
    }
    const float y1 = reference.y * s;
    const float y2 = (reference.y + reference.h) * s;

    HudPieceRects result;
    result.reference = reference;
    result.art = scaledRect(x1, y1, x2, y2);
    result.logical = toLogical(result.art);
    return result;
}

HudPieceRects HudLayout::panelSubRect(HudPanel panel, const Recti &relative) const {
    const HudPieceRects panelRects = this->panel(panel);
    if (panelRects.reference.isEmpty())
        return {};

    const Recti reference(panelRects.reference.x + relative.x, panelRects.reference.y + relative.y,
                          relative.w, relative.h);
    return rectFromReference(reference, panel != HUD_PANEL_STATUS);
}

HudPieceRects HudLayout::followerArrowAt(int arrowIndex) const {
    const HudPieceRects panel = this->panel(HUD_PANEL_FOLLOWERS);
    if (panel.reference.isEmpty())
        return {};

    const int x = panel.reference.x + followerMargin + arrowIndex * followerArrowStep;
    const int y = panel.reference.y + panel.reference.h - followerMargin - followerArrowHeight;
    return rectFromReference(Recti(x, y, followerArrowWidth, followerArrowHeight), true);
}

bool HudLayout::isPanelShown(HudPanel panel, const Recti &art) const {
    if (art.isEmpty())
        return false;

    switch (panel) {
    case HUD_PANEL_STATUS:
        // The status panel is centered on the window, and the classic 640x480 core is centered too, so the status
        // stays aligned to the classic band while an internal screen is open.
        return _input.visible.status;
    case HUD_PANEL_FOLLOWERS:
        return _input.visible.followers && !collapsesForScreen();
    case HUD_PANEL_LIBRARY:
        return _input.visible.library && !collapsesForScreen();
    case HUD_PANEL_MINIMAP:
        return _input.visible.minimap && !collapsesForScreen();
    default:
        return false;
    }
}

bool HudLayout::collapsesForScreen() const {
    if (_input.screen != HUD_INTERNAL_SCREEN_RIGHT_PANEL)
        return false;
    // Books leave the classic right panel free, so only screens that use it collapse the right column and the
    // minimap. The whole column retracts when any of its panels would overlap the classic 640x480 core.
    for (HudPanel panel : {HUD_PANEL_FOLLOWERS, HUD_PANEL_LIBRARY, HUD_PANEL_MINIMAP}) {
        const Recti reference = panelReference(panel, _input.partyMemberCount, _followerPortraitCount);
        if (reference.isEmpty())
            continue;
        if (rectFromReference(reference, true).art.intersects(classicCore()))
            return true;
    }
    return false;
}

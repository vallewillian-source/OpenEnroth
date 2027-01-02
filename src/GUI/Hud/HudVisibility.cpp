#include "HudVisibility.h"

bool hudPanelStoredVisible(const HudPanelVisibility &stored, HudPanel panel) {
    switch (panel) {
    case HudPanel::HUD_PANEL_STATUS:
        return stored.status;
    case HudPanel::HUD_PANEL_FOLLOWERS:
        return stored.followers;
    case HudPanel::HUD_PANEL_LIBRARY:
        return stored.library;
    case HudPanel::HUD_PANEL_MINIMAP:
        return stored.minimap;
    default:
        return false;
    }
}

void toggleHudPanel(HudPanelVisibility &stored, HudPanel panel) {
    switch (panel) {
    case HudPanel::HUD_PANEL_STATUS:
        stored.status = !stored.status;
        break;
    case HudPanel::HUD_PANEL_FOLLOWERS:
        stored.followers = !stored.followers;
        break;
    case HudPanel::HUD_PANEL_LIBRARY:
        stored.library = !stored.library;
        break;
    case HudPanel::HUD_PANEL_MINIMAP:
        stored.minimap = !stored.minimap;
        break;
    default:
        break;
    }
}

HudPanelVisibility effectiveHudPanelVisibility(const HudPanelVisibility &stored, bool forceStatusVisible) {
    HudPanelVisibility result = stored;
    if (forceStatusVisible)
        result.status = true;
    return result;
}

#pragma once

#include "HudLayout.h"

/**
 * Stored visibility of one HUD panel.
 *
 * @param stored                    Visibility stored in the configuration.
 * @param panel                     Panel to query.
 * @return                          Stored visibility of the panel.
 */
[[nodiscard]] bool hudPanelStoredVisible(const HudPanelVisibility &stored, HudPanel panel);

/**
 * Toggle the stored visibility of one HUD panel.
 *
 * @param stored                    Visibility stored in the configuration.
 * @param panel                     Panel to toggle.
 */
void toggleHudPanel(HudPanelVisibility &stored, HudPanel panel);

/**
 * Project the stored visibility onto the visibility consumed by HudLayout for one frame.
 *
 * The status panel is forced visible while a spell asks for a target or an internal screen needs it, even when the
 * stored visibility hides it. Every other panel keeps its stored visibility.
 *
 * @param stored                    Visibility stored in the configuration.
 * @param forceStatusVisible       Whether the current frame needs the status panel regardless of the stored value.
 * @return                          Visibility to feed to HudLayout for this frame.
 */
[[nodiscard]] HudPanelVisibility effectiveHudPanelVisibility(const HudPanelVisibility &stored, bool forceStatusVisible);

#include "MinimapWidget.h"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "Engine/Engine.h"
#include "Engine/Evt/Processor.h"
#include "Engine/Graphics/BSPModel.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Indoor.h"
#include "Engine/Graphics/Outdoor.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Graphics/Viewport.h"
#include "Engine/Objects/Actor.h"
#include "Engine/Objects/Decoration.h"
#include "Engine/Objects/NPC.h"
#include "Engine/Objects/SpriteObject.h"
#include "Engine/Party.h"
#include "Engine/Tables/MapTable.h"
#include "Engine/Tables/ObjectTable.h"

#include "GUI/GUIWindow.h"
#include "GUI/UI/UIGame.h"

#include "Io/Mouse.h"

#include "Utility/Math/TrigLut.h"

void GameUI_DrawMinimap(const Recti &rect, int zoom) {
    int LineGreyDim;
    int pPoint_X;
    int pPoint_Y;
    signed int xpixoffset16;
    signed int ypixoffset16;
    Color pColor;

    Pointi center = rect.center();
    render->SetUIClipRect(rect);

    bool bWizardEyeActive = pParty->wizardEyeActive();
    Mastery uWizardEyeSkillLevel = pParty->wizardEyeSkillLevel();
    if (CheckHiredNPCSpeciality(NPC_PROFESSION_CARTOGRAPHER)) {
        bWizardEyeActive = true;
        uWizardEyeSkillLevel = uWizardEyeSkillLevel > MASTERY_EXPERT ? uWizardEyeSkillLevel : MASTERY_EXPERT;
    }

    if (engine->config->debug.WizardEye.value()) {
        bWizardEyeActive = true;
        uWizardEyeSkillLevel = MASTERY_MASTER;
    }

    if (uCurrentlyLoadedLevelType == LEVEL_OUTDOOR) {
        // TODO(captainurist): function-local static that owns a texture, make it a member.
        static std::unique_ptr<GraphicsImage> minimaptemp;

        bool partymoved = true; // TODO(pskelton): actually check for party movement

        if (partymoved) {
            int imageWidth = viewparams->location_minimap->width();
            int imageHeight = viewparams->location_minimap->height();
            int64_t halfExtent = pOutdoor->pTerrain.mapHalfExtent();

            // Party position in fixpoint image coordinates (16.16). The minimap image covers the whole map.
            int64_t partyx16 = static_cast<int64_t>(pParty->pos.x + halfExtent) * imageWidth * 65536 / (2 * halfExtent);
            int64_t partyy16 = static_cast<int64_t>(halfExtent - pParty->pos.y) * imageHeight * 65536 / (2 * halfExtent);

            // Top-left corner position in fixpoint image coordinates.
            int64_t startx16 = partyx16 - (static_cast<int64_t>(rect.w) << 16) / (2 * zoom) * imageWidth;
            int64_t starty16 = partyy16 - (static_cast<int64_t>(rect.h) << 16) / (2 * zoom) * imageHeight;

            // TODO(pskelton): could stretch texture rather than rescale
            assert(rect.w == 137 && rect.h == 117);

            RgbaImage minimapImage = RgbaImage::solid(colorTable.Black, rect.size());
            const RgbaImage &minimap = viewparams->location_minimap->rgba();
            int64_t stepX16 = (static_cast<int64_t>(1) << 16) * imageWidth / zoom;
            int64_t stepY16 = (static_cast<int64_t>(1) << 16) * imageHeight / zoom;
            int64_t srcY16 = starty16;
            for (int dstY = 0; dstY < rect.h; ++dstY, srcY16 += stepY16) {
                int srcY = static_cast<int>(srcY16 >> 16);
                if (srcY < 0 || srcY >= imageHeight)
                    continue;
                std::span<Color> dstLine = minimapImage[dstY];
                std::span<const Color> srcLine = minimap[srcY];
                int64_t srcX16 = startx16;
                for (int dstX = 0; dstX < rect.w; ++dstX, srcX16 += stepX16) {
                    int srcX = static_cast<int>(srcX16 >> 16);
                    if (srcX >= 0 && srcX < imageWidth)
                        dstLine[dstX] = srcLine[srcX];
                }
            }

            // draw image
            minimaptemp = GraphicsImage::Create(std::move(minimapImage));
            render->DrawQuad2D(minimaptemp, rect.topLeft());
        } else {
            // no need to update map - just redraw
            render->DrawQuad2D(minimaptemp, rect.topLeft());
        }
        render->BeginLines2D();
    } else if (uCurrentlyLoadedLevelType == LEVEL_INDOOR) {
        render->FillRect(rect, colorTable.NavyBlue);
        uNumBlueFacesInBLVMinimap = 0;
        render->BeginLines2D();
        for (unsigned i = 0; i < (unsigned)pIndoor->mapOutlines.size(); ++i) {
            BLVMapOutline *pOutline = &pIndoor->mapOutlines[i];

            if (pIndoor->faces[pOutline->uFace1ID].Visible() &&
                pIndoor->faces[pOutline->uFace2ID].Visible()) {
                if (pOutline->uFlags & 1 || pIndoor->faces[pOutline->uFace1ID].attributes & FACE_SeenByParty ||
                    pIndoor->faces[pOutline->uFace2ID].attributes & FACE_SeenByParty) {
                    pOutline->uFlags = pOutline->uFlags | 1;
                    pIndoor->_visible_outlines[i >> 3] |= 1 << (7 - i % 8);

                    // Outdoor map size is 65536 x 65536, so we're normalizing the coords the same way it's done for
                    // outdoor maps.
                    Vec2f Vert1 = (pIndoor->vertices[pIndoor->mapOutlines[i].uVertex1ID] - pParty->pos).xy() / 65536.0f;
                    Vec2f Vert2 = (pIndoor->vertices[pIndoor->mapOutlines[i].uVertex2ID] - pParty->pos).xy() / 65536.0f;

                    // In-game VS screen-space Y are flipped.
                    Vert1.y = -Vert1.y;
                    Vert2.y = -Vert2.y;

                    Vec2i linea = center + (zoom * Vert1).toInt();
                    Vec2i lineb = center + (zoom * Vert2).toInt();

                    if (bWizardEyeActive && uWizardEyeSkillLevel >= MASTERY_MASTER &&
                        (pIndoor->faces[pOutline->uFace1ID].Clickable() ||
                            pIndoor->faces[pOutline->uFace2ID].Clickable()) &&
                        (pIndoor->faces[pOutline->uFace1ID].eventId ||
                            pIndoor->faces[pOutline->uFace2ID].eventId)) {
                        if (uNumBlueFacesInBLVMinimap < 49) {
                            pBlueFacesInBLVMinimapIDs[uNumBlueFacesInBLVMinimap++] = i;
                            continue;
                        }
                    }

                    LineGreyDim = std::abs(pOutline->sZ - pParty->pos.z) / 8;
                    if (LineGreyDim > 100) LineGreyDim = 100;
                    render->RasterLine2D(linea, lineb, viewparams->pPalette.colors[-LineGreyDim + 200]);
                }
            }
        }

        for (unsigned i = 0; i < uNumBlueFacesInBLVMinimap; ++i) {
            BLVMapOutline *pOutline = &pIndoor->mapOutlines[pBlueFacesInBLVMinimapIDs[i]];
            int pX = center.x + zoom * (pIndoor->vertices[pOutline->uVertex1ID].x - pParty->pos.x) / 65536.0f;
            int pY = center.y - zoom * (pIndoor->vertices[pOutline->uVertex1ID].y - pParty->pos.y) / 65536.0f;
            int pZ = center.x + zoom * (pIndoor->vertices[pOutline->uVertex2ID].x - pParty->pos.x) / 65536.0f;
            int pW = center.y - zoom * (pIndoor->vertices[pOutline->uVertex2ID].y - pParty->pos.y) / 65536.0f;
            render->RasterLine2D(Pointi(pX, pY), Pointi(pZ, pW), ui_game_minimap_outline_color);
        }
    }

    // opengl needs slightly modified lines to show up properly
    int lineadj = 1;
    float minimapWorldSpan = uCurrentlyLoadedLevelType == LEVEL_OUTDOOR ? 2.0f * pOutdoor->pTerrain.mapHalfExtent() : 65536.0f;

    // draw objects on the minimap
    if (bWizardEyeActive) {
        if (uWizardEyeSkillLevel >= MASTERY_EXPERT) {
            for (unsigned i = 0; i < pSpriteObjects.size(); ++i) {
                if (pSpriteObjects[i].spriteId == SPRITE_NULL || !pSpriteObjects[i].uObjectDescID)
                    continue;
                // if (uWizardEyeSkillLevel == 1
                pPoint_X = center.x + (pSpriteObjects[i].vPosition.x - pParty->pos.x) * zoom / minimapWorldSpan;
                pPoint_Y = center.y - (pSpriteObjects[i].vPosition.y - pParty->pos.y) * zoom / minimapWorldSpan;
                // if ( pPoint_X >= render->raster_clip_x && pPoint_X <=
                // render->raster_clip_z &&
                //     pPoint_Y >= render->raster_clip_y && pPoint_Y <=
                //     render->raster_clip_w)
                {
                    if (pObjectTable->pObjects[pSpriteObjects[i].uObjectDescID]
                            .uFlags &
                        OBJECT_DESC_UNPICKABLE) {
                        render->RasterLine2D(Pointi(pPoint_X, pPoint_Y), Pointi(pPoint_X + 1, pPoint_Y + 1),
                                             ui_game_minimap_projectile_color);
                    } else if (zoom > 512) {
                        render->RasterLine2D(Pointi(pPoint_X - 2, pPoint_Y), Pointi(pPoint_X - 2, pPoint_Y + 1 + lineadj),
                                             ui_game_minimap_treasure_color);
                        render->RasterLine2D(Pointi(pPoint_X - 1, pPoint_Y - 1), Pointi(pPoint_X - 1, pPoint_Y + 1 + lineadj),
                                             ui_game_minimap_treasure_color);
                        render->RasterLine2D(Pointi(pPoint_X, pPoint_Y - 2), Pointi(pPoint_X, pPoint_Y + 1 + lineadj),
                                             ui_game_minimap_treasure_color);
                        render->RasterLine2D(Pointi(pPoint_X + 1, pPoint_Y - 1), Pointi(pPoint_X + 1, pPoint_Y + 1 + lineadj),
                                             ui_game_minimap_treasure_color);
                        render->RasterLine2D(Pointi(pPoint_X + 2, pPoint_Y), Pointi(pPoint_X + 2, pPoint_Y + 1 + lineadj),
                                             ui_game_minimap_treasure_color);
                    } else {
                        render->RasterLine2D(Pointi(pPoint_X - 1, pPoint_Y - 1), Pointi(pPoint_X - 1, pPoint_Y + lineadj),
                                             ui_game_minimap_treasure_color);
                        render->RasterLine2D(Pointi(pPoint_X, pPoint_Y - 1), Pointi(pPoint_X, pPoint_Y + lineadj),
                                             ui_game_minimap_treasure_color);
                    }
                }
            }
        }
        for (const Actor &actor : pActors) {
            if (actor.aiState != Removed &&
                actor.aiState != Disabled &&
                (actor.aiState == Dead || actor.ActorNearby())) {
                pPoint_X = center.x + (actor.pos.x - pParty->pos.x) * zoom / minimapWorldSpan;
                pPoint_Y = center.y - (actor.pos.y - pParty->pos.y) * zoom / minimapWorldSpan;
                // if ( pPoint_X >= render->raster_clip_x && pPoint_X <=
                // render->raster_clip_z
                //  && pPoint_Y >= render->raster_clip_y && pPoint_Y <=
                //  render->raster_clip_w )
                {
                    pColor = ui_game_minimap_actor_friendly_color;
                    if (actor.attributes & ACTOR_HOSTILE)
                        pColor = ui_game_minimap_actor_hostile_color;
                    if (actor.aiState == Dead)
                        pColor = ui_game_minimap_actor_corpse_color;
                    if (zoom > 1024) {
                        render->RasterLine2D(Pointi(pPoint_X - 2, pPoint_Y - 1), Pointi(pPoint_X - 2, pPoint_Y + 1 + lineadj),
                                             pColor);
                        render->RasterLine2D(Pointi(pPoint_X - 1, pPoint_Y - 2), Pointi(pPoint_X - 1, pPoint_Y + 2 + lineadj),
                                             pColor);
                        render->RasterLine2D(Pointi(pPoint_X, pPoint_Y - 2), Pointi(pPoint_X, pPoint_Y + 2 + lineadj),
                                             pColor);
                        render->RasterLine2D(Pointi(pPoint_X + 1, pPoint_Y - 2), Pointi(pPoint_X + 1, pPoint_Y + 2 + lineadj),
                                             pColor);
                        render->RasterLine2D(Pointi(pPoint_X + 2, pPoint_Y - 1), Pointi(pPoint_X + 2, pPoint_Y + 1 + lineadj),
                                             pColor);
                    } else {
                        render->RasterLine2D(Pointi(pPoint_X - 1, pPoint_Y - 1), Pointi(pPoint_X - 1, pPoint_Y + lineadj),
                                             pColor);
                        render->RasterLine2D(Pointi(pPoint_X, pPoint_Y - 1), Pointi(pPoint_X, pPoint_Y + lineadj),
                                             pColor);
                    }
                }
            }
        }
        for (unsigned i = 0; i < (signed int)pLevelDecorations.size(); ++i) {
            if (pLevelDecorations[i].uFlags & LEVEL_DECORATION_VISIBLE_ON_MAP) {
                pPoint_X = center.x + (pLevelDecorations[i].vPosition.x - pParty->pos.x) * zoom / minimapWorldSpan;
                pPoint_Y = center.y - (pLevelDecorations[i].vPosition.y - pParty->pos.y) * zoom / minimapWorldSpan;

                // if ( pPoint_X >= render->raster_clip_x && pPoint_X <=
                // render->raster_clip_z
                //  && pPoint_Y >= render->raster_clip_y && pPoint_Y <=
                //  render->raster_clip_w )
                {
                    if ((signed int)zoom > 512) {
                        render->RasterLine2D(Pointi(pPoint_X - 1, pPoint_Y - 1), Pointi(pPoint_X - 1, pPoint_Y + 1), ui_game_minimap_decoration_color_1);
                        render->RasterLine2D(Pointi(pPoint_X, pPoint_Y - 1), Pointi(pPoint_X, pPoint_Y + 1), ui_game_minimap_decoration_color_1);
                        render->RasterLine2D(Pointi(pPoint_X + 1, pPoint_Y - 1), Pointi(pPoint_X + 1, pPoint_Y + 1), ui_game_minimap_decoration_color_1);
                    } else {
                        render->RasterLine2D(Pointi(pPoint_X, pPoint_Y), Pointi(pPoint_X, pPoint_Y), ui_game_minimap_decoration_color_1);
                    }
                }
            }
        }
    }

    render->EndLines2D();

    // draw arrow on the minimap(include. Ritor1)
    unsigned arrow_idx;
    int rotate = pParty->_viewYaw & TrigLUT.uDoublePiMask;
    if (rotate <= 1920) arrow_idx = 6;
    if (rotate < 1664) arrow_idx = 5;
    if (rotate <= 1408) arrow_idx = 4;
    if (rotate < 1152) arrow_idx = 3;
    if (rotate <= 896) arrow_idx = 2;
    if (rotate < 640) arrow_idx = 1;
    if (rotate <= 384) arrow_idx = 0;
    if (rotate < 128 || rotate > 1920) arrow_idx = 7;
    render->DrawQuad2D(game_ui_minimap_dirs[arrow_idx], {center.x - 3, center.y - 3});

    render->SetUIClipRect(Recti(541, 0, 26, 480));
    render->DrawQuad2D(game_ui_minimap_compass, {static_cast<int>(floorf((pParty->_viewYaw * 0.1171875) + 0.5f) + 285), 136});
    render->ResetUIClipRect();
    render->DrawQuad2D(game_ui_minimap_frame, {468, 0});
}

static void setMinimapPixel(RgbaImage &image, Pointi pos, Color color) {
    if (pos.x < 0 || pos.y < 0 || pos.x >= image.width() || pos.y >= image.height())
        return;
    image[pos.y][pos.x] = color;
}

static void drawMinimapLine(RgbaImage &image, Pointi from, Pointi to, Color color) {
    const int dx = std::abs(to.x - from.x);
    const int dy = -std::abs(to.y - from.y);
    const int stepX = from.x < to.x ? 1 : -1;
    const int stepY = from.y < to.y ? 1 : -1;
    int error = dx + dy;
    Pointi pos = from;
    while (true) {
        setMinimapPixel(image, pos, color);
        if (pos.x == to.x && pos.y == to.y)
            break;
        const int doubled = 2 * error;
        if (doubled >= dy) {
            error += dy;
            pos.x += stepX;
        }
        if (doubled <= dx) {
            error += dx;
            pos.y += stepY;
        }
    }
}

static void drawMinimapDot(RgbaImage &image, Pointi center, int dotSize, Color color) {
    const int half = dotSize / 2;
    for (int y = center.y - half; y < center.y - half + dotSize; ++y)
        for (int x = center.x - half; x < center.x - half + dotSize; ++x)
            setMinimapPixel(image, {x, y}, color);
}

static void blitMinimapImage(RgbaImage &dst, const RgbaImage &src, Pointi dstTopLeft) {
    for (int y = 0; y < src.height(); ++y) {
        for (int x = 0; x < src.width(); ++x) {
            const int dstX = dstTopLeft.x + x;
            const int dstY = dstTopLeft.y + y;
            if (dstX < 0 || dstY < 0 || dstX >= dst.width() || dstY >= dst.height())
                continue;
            const Color srcColor = src[y][x];
            if (srcColor.a == 0)
                continue;
            if (srcColor.a == 255) {
                dst[dstY][dstX] = srcColor;
                continue;
            }
            const Color dstColor = dst[dstY][dstX];
            const int alpha = srcColor.a;
            dst[dstY][dstX] = Color(
                static_cast<uint8_t>((srcColor.r * alpha + dstColor.r * (255 - alpha)) / 255),
                static_cast<uint8_t>((srcColor.g * alpha + dstColor.g * (255 - alpha)) / 255),
                static_cast<uint8_t>((srcColor.b * alpha + dstColor.b * (255 - alpha)) / 255));
        }
    }
}

RgbaImage GameUI_RenderMinimapImage(Sizei size, int zoom) {
    if (size.w <= 0 || size.h <= 0)
        return RgbaImage::solid(colorTable.Black, Sizei(1, 1));

    const double scaleX = static_cast<double>(size.w) / 137.0;
    const double scaleY = static_cast<double>(size.h) / 117.0;
    const Pointi center{size.w / 2, size.h / 2};

    bool bWizardEyeActive = pParty->wizardEyeActive();
    Mastery uWizardEyeSkillLevel = pParty->wizardEyeSkillLevel();
    if (CheckHiredNPCSpeciality(NPC_PROFESSION_CARTOGRAPHER)) {
        bWizardEyeActive = true;
        uWizardEyeSkillLevel = uWizardEyeSkillLevel > MASTERY_EXPERT ? uWizardEyeSkillLevel : MASTERY_EXPERT;
    }
    if (engine->config->debug.WizardEye.value()) {
        bWizardEyeActive = true;
        uWizardEyeSkillLevel = MASTERY_MASTER;
    }

    RgbaImage image;
    if (uCurrentlyLoadedLevelType == LEVEL_OUTDOOR) {
        image = RgbaImage::solid(colorTable.Black, size);
        const int imageWidth = viewparams->location_minimap->width();
        const int imageHeight = viewparams->location_minimap->height();
        const double halfExtent = static_cast<double>(pOutdoor->pTerrain.mapHalfExtent());
        const double partyImageX = (static_cast<double>(pParty->pos.x) + halfExtent) * imageWidth / (2.0 * halfExtent);
        const double partyImageY = (halfExtent - static_cast<double>(pParty->pos.y)) * imageHeight / (2.0 * halfExtent);
        const double srcPerDstX = static_cast<double>(imageWidth) / (zoom * scaleX);
        const double srcPerDstY = static_cast<double>(imageHeight) / (zoom * scaleY);
        const RgbaImage &minimap = viewparams->location_minimap->rgba();
        for (int dstY = 0; dstY < size.h; ++dstY) {
            const int srcY = static_cast<int>(partyImageY + (dstY - center.y) * srcPerDstY);
            if (srcY < 0 || srcY >= imageHeight)
                continue;
            std::span<Color> dstLine = image[dstY];
            std::span<const Color> srcLine = minimap[srcY];
            for (int dstX = 0; dstX < size.w; ++dstX) {
                const int srcX = static_cast<int>(partyImageX + (dstX - center.x) * srcPerDstX);
                if (srcX >= 0 && srcX < imageWidth)
                    dstLine[dstX] = srcLine[srcX];
            }
        }
    } else if (uCurrentlyLoadedLevelType == LEVEL_INDOOR) {
        image = RgbaImage::solid(colorTable.NavyBlue, size);
        std::vector<unsigned> blueFaces;
        for (unsigned i = 0; i < (unsigned)pIndoor->mapOutlines.size(); ++i) {
            BLVMapOutline *pOutline = &pIndoor->mapOutlines[i];
            if (pIndoor->faces[pOutline->uFace1ID].Visible() &&
                pIndoor->faces[pOutline->uFace2ID].Visible()) {
                if (pOutline->uFlags & 1 || pIndoor->faces[pOutline->uFace1ID].attributes & FACE_SeenByParty ||
                    pIndoor->faces[pOutline->uFace2ID].attributes & FACE_SeenByParty) {
                    pOutline->uFlags = pOutline->uFlags | 1;
                    pIndoor->_visible_outlines[i >> 3] |= 1 << (7 - i % 8);

                    Vec2f vert1 = (pIndoor->vertices[pOutline->uVertex1ID] - pParty->pos).xy() / 65536.0f;
                    Vec2f vert2 = (pIndoor->vertices[pOutline->uVertex2ID] - pParty->pos).xy() / 65536.0f;
                    vert1.y = -vert1.y;
                    vert2.y = -vert2.y;

                    const Pointi linea{center.x + static_cast<int>(zoom * vert1.x * scaleX),
                                       center.y + static_cast<int>(zoom * vert1.y * scaleY)};
                    const Pointi lineb{center.x + static_cast<int>(zoom * vert2.x * scaleX),
                                       center.y + static_cast<int>(zoom * vert2.y * scaleY)};

                    if (bWizardEyeActive && uWizardEyeSkillLevel >= MASTERY_MASTER &&
                        (pIndoor->faces[pOutline->uFace1ID].Clickable() ||
                            pIndoor->faces[pOutline->uFace2ID].Clickable()) &&
                        (pIndoor->faces[pOutline->uFace1ID].eventId ||
                            pIndoor->faces[pOutline->uFace2ID].eventId)) {
                        if (blueFaces.size() < 49)
                            blueFaces.push_back(i);
                        continue;
                    }

                    int lineGreyDim = std::abs(pOutline->sZ - pParty->pos.z) / 8;
                    if (lineGreyDim > 100)
                        lineGreyDim = 100;
                    drawMinimapLine(image, linea, lineb, viewparams->pPalette.colors[-lineGreyDim + 200]);
                }
            }
        }

        for (unsigned outlineId : blueFaces) {
            BLVMapOutline *pOutline = &pIndoor->mapOutlines[outlineId];
            const Pointi pointA{center.x + static_cast<int>(zoom * (pIndoor->vertices[pOutline->uVertex1ID].x - pParty->pos.x) / 65536.0f * scaleX),
                                center.y - static_cast<int>(zoom * (pIndoor->vertices[pOutline->uVertex1ID].y - pParty->pos.y) / 65536.0f * scaleY)};
            const Pointi pointB{center.x + static_cast<int>(zoom * (pIndoor->vertices[pOutline->uVertex2ID].x - pParty->pos.x) / 65536.0f * scaleX),
                                center.y - static_cast<int>(zoom * (pIndoor->vertices[pOutline->uVertex2ID].y - pParty->pos.y) / 65536.0f * scaleY)};
            drawMinimapLine(image, pointA, pointB, ui_game_minimap_outline_color);
        }
    } else {
        image = RgbaImage::solid(colorTable.Black, size);
    }

    const float minimapWorldSpan = uCurrentlyLoadedLevelType == LEVEL_OUTDOOR
        ? 2.0f * static_cast<float>(pOutdoor->pTerrain.mapHalfExtent()) : 65536.0f;
    const int smallDot = std::max(1, static_cast<int>(std::lround(scaleX)));
    const int largeDot = std::max(1, static_cast<int>(std::lround(3.0 * scaleX)));

    auto toImagePoint = [&](float worldX, float worldY) {
        return Pointi(center.x + static_cast<int>((worldX - pParty->pos.x) * zoom * scaleX / minimapWorldSpan),
                      center.y - static_cast<int>((worldY - pParty->pos.y) * zoom * scaleY / minimapWorldSpan));
    };

    if (bWizardEyeActive) {
        if (uWizardEyeSkillLevel >= MASTERY_EXPERT) {
            for (unsigned i = 0; i < pSpriteObjects.size(); ++i) {
                if (pSpriteObjects[i].spriteId == SPRITE_NULL || !pSpriteObjects[i].uObjectDescID)
                    continue;
                const Pointi point = toImagePoint(pSpriteObjects[i].vPosition.x, pSpriteObjects[i].vPosition.y);
                if (pObjectTable->pObjects[pSpriteObjects[i].uObjectDescID].uFlags & OBJECT_DESC_UNPICKABLE) {
                    drawMinimapDot(image, point, smallDot, ui_game_minimap_projectile_color);
                } else {
                    drawMinimapDot(image, point, zoom > 512 ? largeDot : smallDot, ui_game_minimap_treasure_color);
                }
            }
        }
        for (const Actor &actor : pActors) {
            if (actor.aiState != Removed && actor.aiState != Disabled &&
                (actor.aiState == Dead || actor.ActorNearby())) {
                Color dotColor = ui_game_minimap_actor_friendly_color;
                if (actor.attributes & ACTOR_HOSTILE)
                    dotColor = ui_game_minimap_actor_hostile_color;
                if (actor.aiState == Dead)
                    dotColor = ui_game_minimap_actor_corpse_color;
                drawMinimapDot(image, toImagePoint(actor.pos.x, actor.pos.y), zoom > 1024 ? largeDot : smallDot, dotColor);
            }
        }
        for (unsigned i = 0; i < (unsigned)pLevelDecorations.size(); ++i) {
            if (pLevelDecorations[i].uFlags & LEVEL_DECORATION_VISIBLE_ON_MAP)
                drawMinimapDot(image, toImagePoint(pLevelDecorations[i].vPosition.x, pLevelDecorations[i].vPosition.y),
                               smallDot,
                               ui_game_minimap_decoration_color_1);
        }
    }

    unsigned arrow_idx;
    const int rotate = pParty->_viewYaw & TrigLUT.uDoublePiMask;
    if (rotate <= 1920) arrow_idx = 6;
    if (rotate < 1664) arrow_idx = 5;
    if (rotate <= 1408) arrow_idx = 4;
    if (rotate < 1152) arrow_idx = 3;
    if (rotate <= 896) arrow_idx = 2;
    if (rotate < 640) arrow_idx = 1;
    if (rotate <= 384) arrow_idx = 0;
    if (rotate < 128 || rotate > 1920) arrow_idx = 7;
    if (game_ui_minimap_dirs[arrow_idx]) {
        const RgbaImage &arrow = game_ui_minimap_dirs[arrow_idx]->rgba();
        blitMinimapImage(image, arrow, {center.x - arrow.width() / 2, center.y - arrow.height() / 2});
    }

    return image;
}

static std::string minimapHintTextAt(Pointi center) {
    double v3;
    int v7;
    int global_coord_X;
    int global_coord_Y;
    int pY;
    int pX;

    std::string result;
    Pointi mousePos = mouse->position();
    pX = mousePos.x;
    pY = mousePos.y;
    if (uCurrentlyLoadedLevelType == LEVEL_OUTDOOR && pOutdoor->pTerrain.isLargeMap())
        v3 = 2.0 * pOutdoor->pTerrain.mapHalfExtent() / viewparams->uMinimapZoom;
    else
        v3 = 1.0 / (float)((signed int)viewparams->uMinimapZoom * 0.000015258789);
    global_coord_X =
        (int64_t)((double)(pX - center.x) * v3 + (double)pParty->pos.x);
    global_coord_Y =
        (int64_t)((double)pParty->pos.y - (double)(pY - center.y) * v3);
    if (uCurrentlyLoadedLevelType != LEVEL_OUTDOOR ||
        pOutdoor->pBModels.empty()) {
        if (engine->_currentLoadedMapId == MAP_INVALID) {
            result = "No Maze Info for this maze on file!";
        } else {
            result = pMapTable->pInfos[engine->_currentLoadedMapId].name;
        }
    } else {
        for (BSPModel &model : pOutdoor->pBModels) {
            v7 = Vec2i((int)model.boundingCenter.x - global_coord_X,
                       (int)model.boundingCenter.y - global_coord_Y).length();
            if (v7 < 2 * model.boundingRadius) {
                for (int faceId : model.faces) {
                    BLVFace &face = pOutdoor->faces[faceId];
                    if (face.eventId) {
                        if (!(face.attributes & FACE_EVENT_IS_HINT)) {
                            std::string hintString = getEventHintString(face.eventId);
                            if (!hintString.empty())
                                result = hintString;
                        }
                    }
                }
                if (!result.empty())
                    return result;
            }
        }
        if (engine->_currentLoadedMapId == MAP_INVALID) {
            result = "No Maze Info for this maze on file!";
        } else {
            result = pMapTable->pInfos[engine->_currentLoadedMapId].name;
        }
        return result;
    }
    return result;
}

std::string GameUI_GetMinimapHintText() {
    return minimapHintTextAt({557, 74});
}

std::string GameUI_GetMinimapHintText(const Recti &viewportRect) {
    return minimapHintTextAt(viewportRect.center());
}

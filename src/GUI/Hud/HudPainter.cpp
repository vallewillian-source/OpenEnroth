#include "HudPainter.h"

#include <algorithm>
#include <cmath>

using enum HudPiece;

static bool isPanelPiece(HudPiece piece) {
    return piece == HUD_PIECE_STATUS_SLOT_BASE || piece == HUD_PIECE_COMP_PAINEL || piece == HUD_PIECE_BIB_PAINEL;
}

static bool isOutlinePiece(HudPiece piece) {
    switch (piece) {
    case HUD_PIECE_STATUS_SLOT_ANEL_NEUTRO:
    case HUD_PIECE_STATUS_SLOT_ANEL_VERDE:
    case HUD_PIECE_STATUS_SLOT_ANEL_AMARELO:
    case HUD_PIECE_STATUS_SLOT_ANEL_VERMELHO:
    case HUD_PIECE_STATUS_SLOT_SELECAO:
    case HUD_PIECE_COMP_MOLDURA_NORMAL:
    case HUD_PIECE_COMP_MOLDURA_SELECIONADO:
    case HUD_PIECE_BIB_LIVRO_SELECIONADO:
    case HUD_PIECE_BIB_LIVRO_AVISO:
        return true;
    default:
        return false;
    }
}

static Color fallbackColor(HudPiece piece) {
    switch (piece) {
    case HUD_PIECE_STATUS_SLOT_BASE:
    case HUD_PIECE_COMP_PAINEL:
    case HUD_PIECE_BIB_PAINEL:
        return hudPalette.Glass;
    case HUD_PIECE_STATUS_SLOT_ANEL_NEUTRO:
        return hudPalette.Neutral;
    case HUD_PIECE_STATUS_SLOT_ANEL_VERDE:
    case HUD_PIECE_STATUS_BARRA_VIDA_VERDE:
        return hudPalette.Green;
    case HUD_PIECE_STATUS_SLOT_ANEL_AMARELO:
    case HUD_PIECE_STATUS_BARRA_VIDA_AMARELA:
        return hudPalette.Yellow;
    case HUD_PIECE_STATUS_SLOT_ANEL_VERMELHO:
    case HUD_PIECE_STATUS_BARRA_VIDA_VERMELHA:
        return hudPalette.Red;
    case HUD_PIECE_STATUS_BARRA_MANA:
        return hudPalette.Mana;
    case HUD_PIECE_STATUS_SLOT_SELECAO:
    case HUD_PIECE_COMP_MOLDURA_SELECIONADO:
    case HUD_PIECE_BIB_LIVRO_SELECIONADO:
        return hudPalette.Ivory;
    case HUD_PIECE_COMP_MOLDURA_NORMAL:
    case HUD_PIECE_BIB_GALHO:
        return hudPalette.Sage;
    case HUD_PIECE_BIB_LIVRO_AVISO:
        return hudPalette.Notice;
    case HUD_PIECE_STATUS_EFEITO_BENCAO:
    case HUD_PIECE_STATUS_EFEITO_PRESERVACAO:
    case HUD_PIECE_STATUS_EFEITO_MAOS_MARTELO:
    case HUD_PIECE_STATUS_EFEITO_REFLEXO_DOR:
    case HUD_PIECE_COMP_SETA_CIMA_SELECIONADO:
    case HUD_PIECE_COMP_SETA_BAIXO_SELECIONADO:
    case HUD_PIECE_BIB_BOTAO_SELECIONADO:
        return hudPalette.Sprout;
    case HUD_PIECE_COMP_SETA_CIMA_DESABILITADO:
    case HUD_PIECE_COMP_SETA_BAIXO_DESABILITADO:
    case HUD_PIECE_BIB_BOTAO_DESABILITADO:
        return hudPalette.Neutral;
    default:
        return hudPalette.Moss;
    }
}

HudPainter::HudPainter(HudSkin &skin, HudDrawTarget &target) : _skin(skin), _target(target) {}

void HudPainter::drawFixed(HudPiece piece, const Recti &dstRect, Color tint) {
    if (dstRect.isEmpty())
        return;

    const RgbaImage *image = _skin.image(piece);
    if (!image) {
        drawFallback(piece, dstRect);
        return;
    }

    _target.drawImage(*image, Recti(0, 0, image->width(), image->height()), dstRect, tint);
}

void HudPainter::drawNineSlice(HudPiece piece, const Recti &dstRect, float scale, Color tint) {
    if (dstRect.isEmpty())
        return;

    const RgbaImage *image = _skin.image(piece);
    if (!image) {
        drawFallback(piece, dstRect);
        return;
    }

    const HudPieceInfo &info = hudPieceInfo(piece);
    const int sw = image->width();
    const int sh = image->height();
    if (info.nineSliceMargin <= 0 || sw <= 0 || sh <= 0) {
        _target.drawImage(*image, Recti(0, 0, sw, sh), dstRect, tint);
        return;
    }

    const int srcMargin = std::min(info.nineSliceMargin, std::min(sw, sh) / 2);
    const int dstMargin = std::clamp(static_cast<int>(std::lround(srcMargin * std::max(scale, 0.0f))), 0,
                                     std::min(dstRect.w, dstRect.h) / 2);
    if (dstMargin <= 0) {
        _target.drawImage(*image, Recti(0, 0, sw, sh), dstRect, tint);
        return;
    }

    const int sx[4] = {0, srcMargin, sw - srcMargin, sw};
    const int sy[4] = {0, srcMargin, sh - srcMargin, sh};
    const int dx[4] = {dstRect.x, dstRect.x + dstMargin, dstRect.x + dstRect.w - dstMargin, dstRect.x + dstRect.w};
    const int dy[4] = {dstRect.y, dstRect.y + dstMargin, dstRect.y + dstRect.h - dstMargin, dstRect.y + dstRect.h};

    for (int row = 0; row < 3; row++) {
        for (int col = 0; col < 3; col++) {
            const int srcW = sx[col + 1] - sx[col];
            const int srcH = sy[row + 1] - sy[row];
            const int dstW = dx[col + 1] - dx[col];
            const int dstH = dy[row + 1] - dy[row];
            if (srcW <= 0 || srcH <= 0 || dstW <= 0 || dstH <= 0)
                continue;
            _target.drawImage(*image, Recti(sx[col], sy[row], srcW, srcH), Recti(dx[col], dy[row], dstW, dstH), tint);
        }
    }
}

void HudPainter::drawClippedBar(HudPiece piece, const Recti &dstRect, float fraction, Color tint) {
    if (dstRect.isEmpty())
        return;

    const float clamped = std::clamp(fraction, 0.0f, 1.0f);
    if (clamped <= 0.0f)
        return;

    const int dstHeight = std::clamp(static_cast<int>(std::lround(dstRect.h * clamped)), 1, dstRect.h);
    const Recti dst(dstRect.x, dstRect.y + dstRect.h - dstHeight, dstRect.w, dstHeight);

    const RgbaImage *image = _skin.image(piece);
    if (!image) {
        _target.fillRect(dst, fallbackColor(piece));
        return;
    }

    const int srcHeight = std::clamp(static_cast<int>(std::lround(image->height() * clamped)), 1, image->height());
    const Recti src(0, image->height() - srcHeight, image->width(), srcHeight);
    _target.drawImage(*image, src, dst, tint);
}

void HudPainter::drawFallback(HudPiece piece, const Recti &dstRect) const {
    if (isOutlinePiece(piece)) {
        drawBorder(dstRect, fallbackColor(piece));
    } else if (isPanelPiece(piece)) {
        _target.fillRect(dstRect, hudPalette.Glass);
        drawBorder(dstRect, hudPalette.Sage);
    } else {
        _target.fillRect(dstRect, fallbackColor(piece));
        drawBorder(dstRect, hudPalette.Sage);
    }
}

void HudPainter::drawBorder(const Recti &dstRect, Color color) const {
    if (dstRect.isEmpty())
        return;

    const int shortest = std::min(dstRect.w, dstRect.h);
    const int thickness = std::min(std::clamp(shortest / 64, 1, 4), shortest);
    _target.fillRect(Recti(dstRect.x, dstRect.y, dstRect.w, thickness), color);
    _target.fillRect(Recti(dstRect.x, dstRect.y + dstRect.h - thickness, dstRect.w, thickness), color);
    _target.fillRect(Recti(dstRect.x, dstRect.y, thickness, dstRect.h), color);
    _target.fillRect(Recti(dstRect.x + dstRect.w - thickness, dstRect.y, thickness, dstRect.h), color);
}

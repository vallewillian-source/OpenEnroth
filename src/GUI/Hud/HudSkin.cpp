#include "HudSkin.h"

#include <cstddef>
#include <utility>

#include "Library/Logger/Logger.h"

HudSkin::HudSkin(HudSkinSource *source) : _source(source) {}

void HudSkin::setSource(HudSkinSource *source) {
    _source = source;
    for (Entry &entry : _entries) {
        entry.requested = false;
        entry.image.reset();
    }
}

HudSkinSource *HudSkin::source() const {
    return _source;
}

const RgbaImage *HudSkin::image(HudPiece piece) {
    const size_t index = static_cast<size_t>(piece);
    if (index >= _entries.size() || !_source)
        return nullptr;

    Entry &entry = _entries[index];
    if (entry.requested)
        return entry.image ? &entry.image : nullptr;

    entry.requested = true;
    RgbaImage loaded = _source->loadPiece(piece);
    if (!loaded)
        return nullptr;

    const HudPieceInfo &info = hudPieceInfo(piece);
    if (loaded.size() != info.size) {
        MM_WARNING("HUD frame '{}' has size {}x{}, expected {}x{}. Using the fallback shape.",
                   info.fileName, loaded.width(), loaded.height(), info.size.w, info.size.h);
        return nullptr;
    }

    entry.image = std::move(loaded);
    return &entry.image;
}

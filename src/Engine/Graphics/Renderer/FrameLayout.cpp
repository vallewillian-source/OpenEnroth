#include "FrameLayout.h"

#include <algorithm>
#include <cmath>

bool FrameLayout::isLayered() const {
    return fullscreenHud || sceneSize != interfaceSize;
}

Recti FrameLayout::toScene(const Recti &rect) const {
    if (!isLayered())
        return rect;

    if (fullscreenHud) {
        double x1 = static_cast<double>(rect.x) * scale + presentRect.x;
        double y1 = static_cast<double>(rect.y) * scale + presentRect.y;
        double x2 = static_cast<double>(rect.x + rect.w) * scale + presentRect.x;
        double y2 = static_cast<double>(rect.y + rect.h) * scale + presentRect.y;
        int left = std::clamp(static_cast<int>(std::lround(x1)), 0, sceneSize.w);
        int top = std::clamp(static_cast<int>(std::lround(y1)), 0, sceneSize.h);
        int right = std::clamp(static_cast<int>(std::lround(x2)), 0, sceneSize.w);
        int bottom = std::clamp(static_cast<int>(std::lround(y2)), 0, sceneSize.h);
        return Recti(left, top, std::max(0, right - left), std::max(0, bottom - top));
    }

    double x1 = static_cast<double>(rect.x) * sceneSize.w / interfaceSize.w;
    double y1 = static_cast<double>(rect.y) * sceneSize.h / interfaceSize.h;
    double x2 = static_cast<double>(rect.x + rect.w) * sceneSize.w / interfaceSize.w;
    double y2 = static_cast<double>(rect.y + rect.h) * sceneSize.h / interfaceSize.h;
    int left = static_cast<int>(std::lround(x1));
    int top = static_cast<int>(std::lround(y1));
    return Recti(left, top, static_cast<int>(std::lround(x2)) - left, static_cast<int>(std::lround(y2)) - top);
}

Pointi FrameLayout::toLogical(Pointi position) const {
    if (!fullscreenHud)
        return position;

    return Pointi(
        static_cast<int>(std::lround((position.x - presentRect.x) / scale)),
        static_cast<int>(std::lround((position.y - presentRect.y) / scale)));
}

Pointi FrameLayout::toWindow(Pointi position) const {
    if (!fullscreenHud)
        return position;

    return Pointi(
        static_cast<int>(std::lround(position.x * scale + presentRect.x)),
        static_cast<int>(std::lround(position.y * scale + presentRect.y)));
}

FrameLayout FrameLayout::compute(Sizei render, Sizei present, bool highResolutionScene, bool fullscreenHud) {
    FrameLayout layout;
    layout.interfaceSize = render;
    layout.sceneSize = render;
    layout.logicalRect = Recti(Pointi(), render);

    if (render.w <= 0 || render.h <= 0)
        return layout;

    float ratio_width = static_cast<float>(present.w) / render.w;
    float ratio_height = static_cast<float>(present.h) / render.h;
    float ratio = std::min(ratio_width, ratio_height);

    float w = render.w * ratio;
    float h = render.h * ratio;

    layout.presentRect.x = static_cast<int>(static_cast<float>(present.w) / 2 - w / 2);
    layout.presentRect.y = static_cast<int>(static_cast<float>(present.h) / 2 - h / 2);
    layout.presentRect.w = static_cast<int>(w);
    layout.presentRect.h = static_cast<int>(h);

    if (fullscreenHud && present.w > 0 && present.h > 0 && ratio > 0) {
        layout.fullscreenHud = true;
        layout.scale = ratio;
        layout.sceneSize = present;

        // The classic interface stays centered at 0..render, the extra width or height expands the logical area.
        double logicalWidth = present.w / static_cast<double>(ratio);
        double logicalHeight = present.h / static_cast<double>(ratio);
        int x = static_cast<int>(std::floor((render.w - logicalWidth) / 2.0));
        int y = static_cast<int>(std::floor((render.h - logicalHeight) / 2.0));
        layout.logicalRect = Recti(x, y, render.w - 2 * x, render.h - 2 * y);
        layout.interfaceSize = layout.logicalRect.size();
    } else if (highResolutionScene && layout.presentRect.w > render.w && layout.presentRect.h > render.h) {
        layout.sceneSize = layout.presentRect.size();
    }

    return layout;
}

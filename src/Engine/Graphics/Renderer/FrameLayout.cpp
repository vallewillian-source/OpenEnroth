#include "FrameLayout.h"

#include <algorithm>
#include <cmath>

bool FrameLayout::isLayered() const {
    return sceneSize != interfaceSize;
}

Recti FrameLayout::toScene(const Recti &rect) const {
    if (!isLayered())
        return rect;

    double x1 = static_cast<double>(rect.x) * sceneSize.w / interfaceSize.w;
    double y1 = static_cast<double>(rect.y) * sceneSize.h / interfaceSize.h;
    double x2 = static_cast<double>(rect.x + rect.w) * sceneSize.w / interfaceSize.w;
    double y2 = static_cast<double>(rect.y + rect.h) * sceneSize.h / interfaceSize.h;
    int left = static_cast<int>(std::lround(x1));
    int top = static_cast<int>(std::lround(y1));
    return Recti(left, top, static_cast<int>(std::lround(x2)) - left, static_cast<int>(std::lround(y2)) - top);
}

FrameLayout FrameLayout::compute(Sizei render, Sizei present, bool highResolutionScene) {
    FrameLayout layout;
    layout.interfaceSize = render;
    layout.sceneSize = render;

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

    if (highResolutionScene && layout.presentRect.w > render.w && layout.presentRect.h > render.h)
        layout.sceneSize = layout.presentRect.size();

    return layout;
}

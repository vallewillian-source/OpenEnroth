#include "Testing/Unit/UnitTest.h"

#include "Engine/Graphics/Renderer/FrameLayout.h"

UNIT_TEST(FrameLayout, LayeredAtOwnerResolution) {
    FrameLayout layout = FrameLayout::compute({640, 480}, {1920, 1080}, true);
    EXPECT_TRUE(layout.isLayered());
    EXPECT_EQ(layout.interfaceSize, Sizei(640, 480));
    EXPECT_EQ(layout.sceneSize, Sizei(1440, 1080));
    EXPECT_EQ(layout.presentRect, Recti(240, 0, 1440, 1080));
}

UNIT_TEST(FrameLayout, Disabled) {
    FrameLayout layout = FrameLayout::compute({640, 480}, {1920, 1080}, false);
    EXPECT_FALSE(layout.isLayered());
    EXPECT_EQ(layout.interfaceSize, Sizei(640, 480));
    EXPECT_EQ(layout.sceneSize, Sizei(640, 480));
    EXPECT_EQ(layout.presentRect, Recti(240, 0, 1440, 1080));
}

UNIT_TEST(FrameLayout, EqualWindow) {
    FrameLayout layout = FrameLayout::compute({640, 480}, {640, 480}, true);
    EXPECT_FALSE(layout.isLayered());
    EXPECT_EQ(layout.sceneSize, Sizei(640, 480));
    EXPECT_EQ(layout.presentRect, Recti(0, 0, 640, 480));
}

UNIT_TEST(FrameLayout, SmallerWindow) {
    FrameLayout layout = FrameLayout::compute({640, 480}, {320, 240}, true);
    EXPECT_FALSE(layout.isLayered());
    EXPECT_EQ(layout.sceneSize, Sizei(640, 480));
    EXPECT_EQ(layout.presentRect, Recti(0, 0, 320, 240));
}

UNIT_TEST(FrameLayout, TallerWindow) {
    FrameLayout layout = FrameLayout::compute({640, 480}, {800, 1000}, true);
    EXPECT_TRUE(layout.isLayered());
    EXPECT_EQ(layout.sceneSize, Sizei(800, 600));
    EXPECT_EQ(layout.presentRect, Recti(0, 200, 800, 600));

    FrameLayout smaller = FrameLayout::compute({640, 480}, {600, 800}, true);
    EXPECT_FALSE(smaller.isLayered());
    EXPECT_EQ(smaller.sceneSize, Sizei(640, 480));
    EXPECT_EQ(smaller.presentRect, Recti(0, 175, 600, 450));
}

UNIT_TEST(FrameLayout, ToScene) {
    FrameLayout layout = FrameLayout::compute({640, 480}, {1920, 1080}, true);
    EXPECT_EQ(layout.toScene(Recti(8, 8, 461, 345)), Recti(18, 18, 1037, 776));
    EXPECT_EQ(layout.toScene(Recti(0, 0, 640, 480)), Recti(0, 0, 1440, 1080));
}

UNIT_TEST(FrameLayout, ToSceneKeepsNeighborsTouching) {
    FrameLayout layout = FrameLayout::compute({640, 480}, {1920, 1080}, true);
    Recti left = layout.toScene(Recti(0, 0, 100, 100));
    Recti right = layout.toScene(Recti(100, 0, 100, 100));
    EXPECT_EQ(left, Recti(0, 0, 225, 225));
    EXPECT_EQ(right, Recti(225, 0, 225, 225));
    EXPECT_EQ(left.x + left.w, right.x);
}

UNIT_TEST(FrameLayout, ToSceneWithoutLayers) {
    FrameLayout layout = FrameLayout::compute({640, 480}, {640, 480}, false);
    EXPECT_EQ(layout.toScene(Recti(8, 8, 461, 345)), Recti(8, 8, 461, 345));
}

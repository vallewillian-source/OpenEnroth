#include "GUI/UI/UIMainMenu.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <utility>

#include "Engine/Engine.h"
#include "Engine/EngineGlobals.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/ModHooks/MenuSkinSource.h"

#include "GUI/GUIButton.h"
#include "GUI/GUIWindow.h"

#include "Io/Mouse.h"

#include "Library/Color/Color.h"
#include "Library/Color/ColorTable.h"
#include "Library/Image/Image.h"
#include "Library/Logger/Logger.h"
#include "Library/Platform/Interface/Platform.h"

constexpr int menuReferenceWidth = 1920;
constexpr int menuReferenceHeight = 1080;
constexpr int menuCoreWidth = 640;
constexpr int menuCoreHeight = 480;

constexpr int menuLogoX = 16;
constexpr int menuLogoY = 16;
constexpr int menuLogoWidth = 300;
constexpr int menuLogoHeight = 200;

constexpr int menuButtonX = 16;
constexpr int menuButtonFirstY = 232;
constexpr int menuButtonStepY = 44;
constexpr int menuButtonWidth = 200;
constexpr int menuButtonHeight = 40;
constexpr int menuButtonHitWidth = menuButtonWidth - 1; // CreateButton adds one to both dimensions.
constexpr int menuButtonHitHeight = menuButtonHeight - 1;

constexpr int menuFoliageOffsetX = -32;
constexpr int menuFoliageOffsetY = -18;
constexpr int menuFoliageWidth = 1984;
constexpr int menuFoliageHeight = 1116;

constexpr int menuPetalCount = 8;
constexpr int menuPetalSize = 32;
constexpr double menuPetalMinX = 300.0;
constexpr double menuPetalMaxX = 1500.0;
constexpr double menuPetalMinSpeed = 22.0;
constexpr double menuPetalMaxSpeed = 40.0;
constexpr double menuPetalDrift = 30.0;
constexpr double menuPetalSpawnSpan = 1144.0; // Screen height plus the margin where petals respawn above the top edge.

struct MenuSkinEntry {
    bool requested = false;
    RgbaImage image;
    std::shared_ptr<GraphicsImage> texture;
};

struct MenuSkinCache {
    bool announced = false;
    MenuSkinSource *source = nullptr;
    std::array<MenuSkinEntry, static_cast<size_t>(std::to_underlying(MenuPiece::MENU_PIECE_COUNT))> entries;
};

// The panels layer caches GPU uploads by image address, so decoded images must keep their address for the whole run.
static MenuSkinCache &menuSkinCache() {
    static MenuSkinCache cache;
    MenuSkinSource *source = engine ? engine->menuSkinSource() : nullptr;
    if (cache.source != source) {
        cache.source = source;
        cache.announced = false;
        for (MenuSkinEntry &entry : cache.entries) {
            entry.requested = false;
            entry.image.reset();
            entry.texture.reset();
        }
    }
    return cache;
}

static const RgbaImage *menuImage(MenuPiece piece) {
    MenuSkinCache &cache = menuSkinCache();
    MenuSkinEntry &entry = cache.entries[static_cast<size_t>(std::to_underlying(piece))];
    if (entry.requested)
        return entry.image ? &entry.image : nullptr;
    entry.requested = true;
    if (!cache.source)
        return nullptr;

    RgbaImage loaded = cache.source->loadPiece(piece);
    if (!loaded)
        return nullptr;

    const MenuPieceInfo &info = menuPieceInfo(piece);
    if (loaded.size() != info.size) {
        MM_WARNING("Main menu image '{}' has size {}x{}, expected {}x{}. Skipping it.",
                   info.fileName, loaded.width(), loaded.height(), info.size.w, info.size.h);
        return nullptr;
    }

    entry.image = std::move(loaded);
    if (!cache.announced) {
        cache.announced = true;
        MM_INFO("Main menu art loaded from mod packages.");
    }
    return &entry.image;
}

static Ptr<GraphicsImage> menuFallbackTexture(MenuPiece piece) {
    MenuSkinCache &cache = menuSkinCache();
    MenuSkinEntry &entry = cache.entries[static_cast<size_t>(std::to_underlying(piece))];
    if (!entry.texture) {
        const RgbaImage *image = menuImage(piece);
        if (!image)
            return nullptr;
        entry.texture = std::shared_ptr<GraphicsImage>(GraphicsImage::Create(RgbaImage::copy(*image)));
    }
    return entry.texture.get();
}

static int menuOptionCount() {
    return static_cast<int>(std::to_underlying(MenuOption::MENU_OPTION_COUNT));
}

static int menuButtonY(int option) {
    return menuButtonFirstY + menuButtonStepY * option;
}

static int buttonPressDrop(int targetHeight) {
    return std::max(1, static_cast<int>(std::lround(2.0 * targetHeight / 90.0)));
}

static Color buttonFallbackColor(MenuButtonState state) {
    if (state == MenuButtonState::MENU_BUTTON_STATE_NORMAL)
        return Color(0x14, 0x23, 0x1A, 120);
    return Color(0x7F, 0xA2, 0x87, 180);
}

static MenuButtonState buttonState(int option, int focusedOption, int pressedOption) {
    if (option == pressedOption)
        return MenuButtonState::MENU_BUTTON_STATE_PRESSED;
    if (option == focusedOption)
        return MenuButtonState::MENU_BUTTON_STATE_SELECTED;
    return MenuButtonState::MENU_BUTTON_STATE_NORMAL;
}

static const RgbaImage *menuButtonImage(MenuOption option, MenuButtonState state) {
    const RgbaImage *image = menuImage(menuButtonPiece(option, state));
    if (!image && state != MenuButtonState::MENU_BUTTON_STATE_NORMAL)
        image = menuImage(menuButtonPiece(option, MenuButtonState::MENU_BUTTON_STATE_NORMAL));
    return image;
}

struct MenuCanvas {
    Recti screen; // Where the 1920x1080 design frame lands on the target, cropped by the target edges.
    float scale = 1.0f;
};

static MenuCanvas menuCanvas(Sizei target) {
    MenuCanvas canvas;
    if (target.w <= 0 || target.h <= 0)
        return canvas;
    canvas.scale = std::max(target.w / static_cast<float>(menuReferenceWidth), target.h / static_cast<float>(menuReferenceHeight));
    const int width = static_cast<int>(std::lround(menuReferenceWidth * canvas.scale));
    const int height = static_cast<int>(std::lround(menuReferenceHeight * canvas.scale));
    canvas.screen = Recti((target.w - width) / 2, (target.h - height) / 2, width, height);
    return canvas;
}

static Recti menuDesignRect(const MenuCanvas &canvas, double x, double y, int width, int height) {
    return Recti(
        canvas.screen.x + static_cast<int>(std::lround(x * canvas.scale)),
        canvas.screen.y + static_cast<int>(std::lround(y * canvas.scale)),
        static_cast<int>(std::lround(width * canvas.scale)),
        static_cast<int>(std::lround(height * canvas.scale)));
}

struct MenuCoreLayout {
    float scale = 1.0f;
    float originX = 0.0f;
    float originY = 0.0f;
};

static MenuCoreLayout menuCoreLayout(Sizei target) {
    MenuCoreLayout layout;
    if (target.w <= 0 || target.h <= 0)
        return layout;
    layout.scale = std::min(target.w / static_cast<float>(menuCoreWidth), target.h / static_cast<float>(menuCoreHeight));
    layout.originX = (target.w - menuCoreWidth * layout.scale) / 2.0f;
    layout.originY = (target.h - menuCoreHeight * layout.scale) / 2.0f;
    return layout;
}

static Recti coreLogicalRect(const MenuCoreLayout &layout, int x, int y, int width, int height) {
    const int left = static_cast<int>(std::lround(layout.originX + x * layout.scale));
    const int top = static_cast<int>(std::lround(layout.originY + y * layout.scale));
    const int right = static_cast<int>(std::lround(layout.originX + (x + width) * layout.scale));
    const int bottom = static_cast<int>(std::lround(layout.originY + (y + height) * layout.scale));
    return Recti(left, top, right - left, bottom - top);
}

static Recti mappedLogicalRect(int x, int y, int width, int height) {
    const Pointi topLeft = render->MapToPresent({x, y});
    const Pointi bottomRight = render->MapToPresent({x + width, y + height});
    return Recti(topLeft.x, topLeft.y, bottomRight.x - topLeft.x, bottomRight.y - topLeft.y);
}

struct MenuPetal {
    double x = 0.0;
    double y = 0.0;
    float alpha = 1.0f;
    int sprite = 0;
};

static std::array<MenuPetal, menuPetalCount> menuPetals(double time) {
    std::array<MenuPetal, menuPetalCount> petals;
    for (int i = 0; i < menuPetalCount; i++) {
        const double baseX = menuPetalMinX + (menuPetalMaxX - menuPetalMinX) * ((i * 3 + 1) % menuPetalCount) / double(menuPetalCount);
        const double speed = menuPetalMinSpeed + (menuPetalMaxSpeed - menuPetalMinSpeed) * ((i * 5) % menuPetalCount) / double(menuPetalCount - 1);
        const double fall = std::fmod(i * menuPetalSpawnSpan / menuPetalCount + time * speed, menuPetalSpawnSpan);
        petals[i].x = baseX + menuPetalDrift * std::sin(time * 0.5 + i * 1.7);
        petals[i].y = fall - menuPetalSize;
        petals[i].alpha = static_cast<float>(0.7 + 0.2 * ((i * 3) % 5) / 4.0);
        petals[i].sprite = i % 3;
    }
    return petals;
}

static MenuPiece petalPiece(const MenuPetal &petal) {
    return static_cast<MenuPiece>(std::to_underlying(MenuPiece::MENU_PIECE_PETAL_1) + petal.sprite);
}

static uint8_t petalAlpha(const MenuPetal &petal) {
    return static_cast<uint8_t>(std::lround(petal.alpha * 255.0f));
}

static void drawPanelImage(const RgbaImage &image, const Recti &dstRect, Color tint = colorTable.White) {
    render->DrawPanelImage(image, Recti(0, 0, image.width(), image.height()), dstRect, tint);
}

static void drawQuad(Ptr<GraphicsImage> image, const Recti &dstRect, Color tint = colorTable.White) {
    render->DrawQuad2D(image, Recti(0, 0, image->width(), image->height()), dstRect, tint);
}

static void drawPanelLayer(int focusedOption, int pressedOption, Sizei target) {
    const MenuCanvas canvas = menuCanvas(target);
    const double time = platform ? platform->tickCount() / 1000.0 : 0.0;

    render->BeginPanelLayer();

    const RgbaImage *background = menuImage(MenuPiece::MENU_PIECE_BACKGROUND);
    if (background) {
        drawPanelImage(*background, canvas.screen);
    } else {
        render->FillPanelRect(Recti(Pointi(0, 0), target), Color(0x14, 0x23, 0x1A));
    }

    const RgbaImage *foliage = menuImage(MenuPiece::MENU_PIECE_FOLIAGE);
    if (foliage) {
        const double swayX = 7.0 * std::sin(0.55 * time);
        const double swayY = 4.0 * std::sin(0.37 * time + 1.0);
        drawPanelImage(*foliage, menuDesignRect(canvas, menuFoliageOffsetX + swayX, menuFoliageOffsetY + swayY, menuFoliageWidth, menuFoliageHeight));
    }

    const RgbaImage *vignette = menuImage(MenuPiece::MENU_PIECE_VIGNETTE);
    if (vignette)
        drawPanelImage(*vignette, canvas.screen);

    for (const MenuPetal &petal : menuPetals(time)) {
        const RgbaImage *image = menuImage(petalPiece(petal));
        if (!image)
            continue;
        drawPanelImage(*image, menuDesignRect(canvas, petal.x, petal.y, menuPetalSize, menuPetalSize), Color(255, 255, 255, petalAlpha(petal)));
    }

    const RgbaImage *logo = menuImage(MenuPiece::MENU_PIECE_LOGO);
    if (logo) {
        drawPanelImage(*logo, mappedLogicalRect(menuLogoX, menuLogoY, menuLogoWidth, menuLogoHeight));
    }

    for (int i = 0; i < menuOptionCount(); i++) {
        const MenuButtonState state = buttonState(i, focusedOption, pressedOption);
        Recti dst = mappedLogicalRect(menuButtonX, menuButtonY(i), menuButtonWidth, menuButtonHeight);
        if (state == MenuButtonState::MENU_BUTTON_STATE_PRESSED)
            dst.y += buttonPressDrop(dst.h);
        const RgbaImage *image = menuButtonImage(static_cast<MenuOption>(i), state);
        if (image) {
            drawPanelImage(*image, dst);
        } else {
            render->FillPanelRect(dst, buttonFallbackColor(state));
        }
    }

    render->EndPanelLayer();
}

static void drawFallback(int focusedOption, int pressedOption, Sizei target) {
    const MenuCanvas canvas = menuCanvas(target);
    const MenuCoreLayout core = menuCoreLayout(target);
    const double time = platform ? platform->tickCount() / 1000.0 : 0.0;

    Ptr<GraphicsImage> background = menuFallbackTexture(MenuPiece::MENU_PIECE_BACKGROUND);
    if (background) {
        drawQuad(background, canvas.screen);
    } else {
        render->FillRect(Recti(Pointi(0, 0), target), Color(0x14, 0x23, 0x1A));
    }

    Ptr<GraphicsImage> foliage = menuFallbackTexture(MenuPiece::MENU_PIECE_FOLIAGE);
    if (foliage) {
        const double swayX = 7.0 * std::sin(0.55 * time);
        const double swayY = 4.0 * std::sin(0.37 * time + 1.0);
        drawQuad(foliage, menuDesignRect(canvas, menuFoliageOffsetX + swayX, menuFoliageOffsetY + swayY, menuFoliageWidth, menuFoliageHeight));
    }

    Ptr<GraphicsImage> vignette = menuFallbackTexture(MenuPiece::MENU_PIECE_VIGNETTE);
    if (vignette)
        drawQuad(vignette, canvas.screen);

    for (const MenuPetal &petal : menuPetals(time)) {
        Ptr<GraphicsImage> image = menuFallbackTexture(petalPiece(petal));
        if (!image)
            continue;
        drawQuad(image, menuDesignRect(canvas, petal.x, petal.y, menuPetalSize, menuPetalSize), Color(255, 255, 255, petalAlpha(petal)));
    }

    Ptr<GraphicsImage> logo = menuFallbackTexture(MenuPiece::MENU_PIECE_LOGO);
    if (logo) {
        drawQuad(logo, coreLogicalRect(core, menuLogoX, menuLogoY, menuLogoWidth, menuLogoHeight));
    }

    for (int i = 0; i < menuOptionCount(); i++) {
        const MenuButtonState state = buttonState(i, focusedOption, pressedOption);
        Recti dst = coreLogicalRect(core, menuButtonX, menuButtonY(i), menuButtonWidth, menuButtonHeight);
        if (state == MenuButtonState::MENU_BUTTON_STATE_PRESSED)
            dst.y += buttonPressDrop(dst.h);
        Ptr<GraphicsImage> image = menuFallbackTexture(menuButtonPiece(static_cast<MenuOption>(i), state));
        if (!image && state != MenuButtonState::MENU_BUTTON_STATE_NORMAL)
            image = menuFallbackTexture(menuButtonPiece(static_cast<MenuOption>(i), MenuButtonState::MENU_BUTTON_STATE_NORMAL));
        if (image) {
            drawQuad(image, dst);
        } else {
            render->FillRect(dst, buttonFallbackColor(state));
        }
    }
}

GUIWindow_MainMenu::GUIWindow_MainMenu() :
    GUIWindow(WINDOW_MAIN_MENU, {0, 0}, render->GetRenderDimensions()) {
    pBtnNew = CreateButton("MainMenu_NewGame", {menuButtonX, menuButtonY(std::to_underlying(MenuOption::MENU_OPTION_NEW_GAME))},
                           {menuButtonHitWidth, menuButtonHitHeight}, BUTTON_TYPE_NORMAL, 0,
                           UIMSG_MainMenu_ShowPartyCreationWnd, 0, INPUT_ACTION_NEW_GAME);
    pBtnLoad = CreateButton("MainMenu_LoadGame", {menuButtonX, menuButtonY(std::to_underlying(MenuOption::MENU_OPTION_LOAD_GAME))},
                            {menuButtonHitWidth, menuButtonHitHeight}, BUTTON_TYPE_NORMAL, 0,
                            UIMSG_MainMenu_ShowLoadWindow, 1, INPUT_ACTION_LOAD_GAME);
    pBtnCredits = CreateButton("MainMenu_Credits", {menuButtonX, menuButtonY(std::to_underlying(MenuOption::MENU_OPTION_CREDITS))},
                               {menuButtonHitWidth, menuButtonHitHeight}, BUTTON_TYPE_NORMAL, 0,
                               UIMSG_ShowCredits, 2, INPUT_ACTION_SHOW_CREDITS);
    pBtnExit = CreateButton("MainMenu_ExitGame", {menuButtonX, menuButtonY(std::to_underlying(MenuOption::MENU_OPTION_EXIT_GAME))},
                            {menuButtonHitWidth, menuButtonHitHeight}, BUTTON_TYPE_NORMAL, 0,
                            UIMSG_ExitToWindows, 3, INPUT_ACTION_EXIT_GAME);
}

GUIWindow_MainMenu::~GUIWindow_MainMenu() = default;

void GUIWindow_MainMenu::Update() {
    if (mouse) {
        const Pointi position = mouse->position();
        if (!_lastMousePosition || *_lastMousePosition != position) {
            _lastMousePosition = position;
            int hovered = -1;
            for (int i = 0; i < static_cast<int>(vButtons.size()); i++) {
                if (vButtons[i]->Contains(position)) {
                    hovered = i;
                    break;
                }
            }
            if (hovered >= 0) {
                _focusedOption = hovered;
                _mouseFocus = true;
            } else if (_mouseFocus) {
                _focusedOption = -1;
                _mouseFocus = false;
            }
        }
    }

    if (render->isFullscreenHud()) {
        const Sizei target = render->GetPresentDimensions();
        if (target.w > 0 && target.h > 0)
            drawPanelLayer(_focusedOption, _pressedOption, target);
    } else {
        const Sizei target = render->GetRenderDimensions();
        if (target.w > 0 && target.h > 0)
            drawFallback(_focusedOption, _pressedOption, target);
    }
}

void GUIWindow_MainMenu::processMessage(UIMessageType message) {
    // Play the sound and change visual connected to the related button
    switch (message) {
    case UIMSG_MainMenu_ShowPartyCreationWnd:
        _pressedOption = std::to_underlying(MenuOption::MENU_OPTION_NEW_GAME);
        new OnButtonClick(pBtnNew->rect.topLeft(), { 0, 0 }, pBtnNew);
        break;
    case UIMSG_MainMenu_ShowLoadWindow:
        _pressedOption = std::to_underlying(MenuOption::MENU_OPTION_LOAD_GAME);
        new OnButtonClick(pBtnLoad->rect.topLeft(), { 0, 0 }, pBtnLoad);
        break;
    case UIMSG_ShowCredits:
        _pressedOption = std::to_underlying(MenuOption::MENU_OPTION_CREDITS);
        new OnButtonClick(pBtnCredits->rect.topLeft(), { 0, 0 }, pBtnCredits);
        break;
    case UIMSG_ExitToWindows:
        _pressedOption = std::to_underlying(MenuOption::MENU_OPTION_EXIT_GAME);
        new OnButtonClick(pBtnExit->rect.topLeft(), { 0, 0 }, pBtnExit);
        break;
    default:
        break;
    }
}

int GUIWindow_MainMenu::focusedOption() const {
    return _focusedOption;
}

void GUIWindow_MainMenu::setFocusedOption(int option) {
    if (option < -1 || option >= static_cast<int>(vButtons.size()))
        option = -1;
    _focusedOption = option;
    _mouseFocus = false;
}

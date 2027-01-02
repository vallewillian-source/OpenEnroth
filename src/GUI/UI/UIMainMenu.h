#pragma once

#include <functional>
#include <memory>
#include <optional>

#include "GUI/GUIWindow.h"

class GUIWindow_MainMenu : public GUIWindow {
 public:
    GUIWindow_MainMenu();
    virtual ~GUIWindow_MainMenu();

    virtual void Update() override;

    void processMessage(UIMessageType messageType);

    /**
     * @return                          Index of the option drawn as selected, or -1 when no option has focus.
     */
    [[nodiscard]] int focusedOption() const;

    /**
     * Selects the option drawn in the selected state. Keyboard and controller input can use it to move the focus.
     *
     * @param option                    Option index from 0 to 3, or -1 to clear the selection.
     */
    void setFocusedOption(int option);

 protected:
    GUIButton *pBtnExit = nullptr;
    GUIButton *pBtnCredits = nullptr;
    GUIButton *pBtnLoad = nullptr;
    GUIButton *pBtnNew = nullptr;

 private:
    int _focusedOption = -1;
    int _pressedOption = -1;
    bool _mouseFocus = false;
    std::optional<Pointi> _lastMousePosition;
};

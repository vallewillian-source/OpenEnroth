#include "KeyboardInputHandler.h"

#include <algorithm>
#include <cmath>
#include <memory>
#include <string>
#include <utility>

#include "Application/GameConfig.h"

#include "Engine/Graphics/Indoor.h"
#include "Engine/Graphics/Weather.h"
#include "Engine/Objects/Actor.h"
#include "Engine/Party.h"
#include "Engine/PartyStamina.h"
#include "Engine/Spells/CastSpellInfo.h"
#include "Engine/TurnEngine/TurnEngine.h"
#include "Engine/Engine.h"

#include "GUI/GUIWindow.h"
#include "GUI/GUIMessageQueue.h"

#include "Utility/Math/TrigLut.h"

#include "GamepadInputRouter.h"
#include "InputEnumFunctions.h"
#include "Mouse.h"

// Delayed keyrepeat registers after 500ms.
static constexpr Duration DELAY_TOGGLE_TIME_FIRST = Duration::fromRealtimeMilliseconds(500);

// Further keyrepeats happen every 1/15th of a second.
static constexpr Duration DELAY_TOGGLE_TIME_PERIOD = Duration::fromRealtimeMilliseconds(67);

std::shared_ptr<Io::KeyboardInputHandler> keyboardInputHandler = nullptr;

AnalogInput currentAnalogInput;

extern InputAction currently_selected_action_for_binding; // 506E68

static bool PartyDoTurnBasedAwareAction(PartyAction action) {
    if (pParty->bTurnBasedModeOn) {
        if (pTurnEngine->turn_stage == TE_WAIT ||
            pTurnEngine->turn_stage == TE_ATTACK ||
            pTurnEngine->uActionPointsLeft <= 0)
            return false;

        pTurnEngine->uActionPointsLeft -= 26;
    }
    pPartyActionQueue->Add(action);
    return true;
}

static bool PartyStrafe(PartyAction direction) {
    if (direction != PARTY_StrafeLeft && direction != PARTY_StrafeRight)
        return false;

    return PartyDoTurnBasedAwareAction(direction);
}

static bool PartyMove(PartyAction direction) {
    if (direction != PARTY_WalkForward && direction != PARTY_RunForward && direction != PARTY_WalkBackward && direction != PARTY_RunBackward)
        return false;

    return PartyDoTurnBasedAwareAction(direction);
}


void Io::KeyboardInputHandler::updateAnalogInput(bool isPaused) {
    _analogInput = AnalogInput();

    if (isPaused || current_screen_type != SCREEN_GAME || (engine && engine->isOverlayOpen())) {
        _lookRemainderYaw = 0.0f;
        _lookRemainderPitch = 0.0f;
        _sprintArmed = false;
        _sprintActive = false;
        _wasMoving = false;
        return;
    }

    float moveX = gamepadController->leftStickX();
    float moveY = gamepadController->leftStickY();
    float moveMagnitude = std::hypot(moveX, moveY);
    float moveDeadzone = _config->controller.MovementDeadzone.value();
    if (moveMagnitude > moveDeadzone) {
        _analogInput.moveX = moveX / moveMagnitude;
        _analogInput.moveY = -moveY / moveMagnitude; // Stick up is negative, forward is positive here.
        _analogInput.moveMagnitude = std::min((moveMagnitude - moveDeadzone) / (1.0f - moveDeadzone), 1.0f);
        _analogInput.moveActive = true;
    }

    float lookX = gamepadController->rightStickX();
    float lookY = gamepadController->rightStickY();
    float lookMagnitude = std::hypot(lookX, lookY);
    float lookDeadzone = _config->controller.LookDeadzone.value();
    if (lookMagnitude > lookDeadzone) {
        float response = std::min((lookMagnitude - lookDeadzone) / (1.0f - lookDeadzone), 1.0f);
        response = std::pow(response, _config->controller.LookCurve.value());
        float dirX = lookX / lookMagnitude;
        float dirY = lookY / lookMagnitude;

        _analogInput.lookYawRate = -dirX * response * _config->controller.LookYawSpeed.value();
        float pitchRate = -dirY * response * _config->controller.LookPitchSpeed.value(); // Stick up looks up.
        if (_config->controller.InvertLookY.value())
            pitchRate = -pitchRate;
        _analogInput.lookPitchRate = pitchRate;

        float elapsedSeconds = animTimer->dt().realtimeSecondsFloat();
        float yawDelta = _analogInput.lookYawRate * elapsedSeconds + _lookRemainderYaw;
        float pitchDelta = _analogInput.lookPitchRate * elapsedSeconds + _lookRemainderPitch;
        int yawStep = static_cast<int>(yawDelta);
        int pitchStep = static_cast<int>(pitchDelta);
        _lookRemainderYaw = yawDelta - yawStep;
        _lookRemainderPitch = pitchDelta - pitchStep;

        pParty->_viewYaw = (pParty->_viewYaw + yawStep) & TrigLUT.uDoublePiMask;
        int pitchLimit = _config->controller.PitchLimit.value();
        pParty->_viewPitch = std::clamp(pParty->_viewPitch + pitchStep, -pitchLimit, pitchLimit);
    } else {
        _lookRemainderYaw = 0.0f;
        _lookRemainderPitch = 0.0f;
    }

    bool turnBased = pParty && pParty->bTurnBasedModeOn;
    bool canSprint = turnBased || partyStamina.canSprint();
    bool sprintPressed = gamepadInputRouter && gamepadInputRouter->isSprintPressedThisFrame();
    bool moving = _analogInput.moveActive;
    if (sprintPressed)
        _sprintArmed = canSprint;

    if (!moving) {
        if (_sprintActive || _wasMoving)
            _sprintArmed = false;
        _sprintActive = false;
    } else if (_sprintArmed && canSprint) {
        _sprintActive = true;
    } else {
        _sprintActive = false;
    }
    _wasMoving = moving;

    float dtSeconds = gameTimer->dt().realtimeSecondsFloat();
    partyStamina.update(_sprintActive, moving, turnBased, dtSeconds);
    if (!turnBased && _sprintActive && partyStamina.isExhausted()) {
        _sprintArmed = false;
        _sprintActive = false;
    }
    _analogInput.sprintActive = _sprintActive;
}

// TODO(pskelton): Move action mapping and keyboard/gamepad state polling into a dedicated input-action dispatcher??
void Io::KeyboardInputHandler::GenerateActions(bool isPaused) {
    bool modernNavigation = _config->controller.ModernNavigation.value();

    // TODO(pskelton): move this out - gamepad axis movement not triggered if stick held in position
    //                 so must use last stored xy
    if (!modernNavigation && mouse && mouse->_mouseLook == Io::Mouse::MouseLookState::Enabled) {
        // TODO(pskelton): config values
        constexpr float GAMEPAD_MOUSE_LOOK_SPEED = 200.0f;
        constexpr float GAMEPAD_MOUSE_LOOK_DEADZONE = 0.25f; // SDL says a released stick can rest up to ~8000 away from zero, out of 32767.
        auto applyDeadzone = [](float value) {
            float magnitude = std::abs(value);
            if (magnitude <= GAMEPAD_MOUSE_LOOK_DEADZONE)
                return 0.0f;

            float remappedMagnitude = (magnitude - GAMEPAD_MOUSE_LOOK_DEADZONE) / (1.0f - GAMEPAD_MOUSE_LOOK_DEADZONE);
            return std::copysign(remappedMagnitude, value);
        };
        float elapsedSeconds = animTimer->dt().realtimeSecondsFloat();
        mouse->DoMouseLook(Pointf(
            applyDeadzone(gamepadController->rightStickX()) * GAMEPAD_MOUSE_LOOK_SPEED * elapsedSeconds,
            applyDeadzone(gamepadController->rightStickY()) * GAMEPAD_MOUSE_LOOK_SPEED * elapsedSeconds
        ));
    }

    if (modernNavigation && gamepadInputRouter)
        gamepadInputRouter->updateContext();

    if (modernNavigation) {
        updateAnalogInput(isPaused);
    } else {
        _analogInput = AnalogInput();
    }
    currentAnalogInput = _analogInput;

    auto isActionTriggered = [&](InputAction action, Duration *repeatTimer, bool *resetTimer, auto *inputController) {
        bool isTriggered = false;
        for (PlatformKey key : {actionMapping->keyFor(action), actionMapping->gamepadKeyFor(action)}) {
            if (mouse->_mouseLook == Io::Mouse::MouseLookState::Enabled &&
                key >= PlatformKey::KEY_GAMEPAD_RIGHTSTICK_LEFT && key <= PlatformKey::KEY_GAMEPAD_RIGHTSTICK_DOWN)
                continue; // The right stick turns the camera in mouse look.

            switch (triggerModeForInputAction(action)) {
            default: assert(false); [[fallthrough]];
            case TRIGGER_ONCE:
                isTriggered = inputController->isKeyPressedThisFrame(key);
                break;
            case TRIGGER_CONTINUOUSLY:
                isTriggered = inputController->isKeyDownThisFrame(key);
                break;
            case TRIGGER_WITH_KEYREPEAT:
                if (inputController->isKeyDownThisFrame(key)) {
                    if (inputController->isKeyPressedThisFrame(key)) {
                        isTriggered = true;
                    } else {
                        *resetTimer = false;
                    }
                    // Big delay after first press, then small delay for repeat.
                    if (*repeatTimer >= DELAY_TOGGLE_TIME_FIRST) {
                        isTriggered = true;
                        *repeatTimer -= DELAY_TOGGLE_TIME_PERIOD;
                    }
                }
                break;
            }

            if (isTriggered)
                break;
        }

        return isTriggered;
    };

    auto isControllerActionTriggered = [&](InputAction action, Duration *repeatTimer, bool *resetTimer) {
        bool isTriggered = false;
        switch (triggerModeForInputAction(action)) {
        default: assert(false); [[fallthrough]];
        case TRIGGER_ONCE:
            isTriggered = gamepadInputRouter->isActionPressedThisFrame(action);
            break;
        case TRIGGER_CONTINUOUSLY:
            isTriggered = gamepadInputRouter->isActionDownThisFrame(action);
            break;
        case TRIGGER_WITH_KEYREPEAT:
            if (gamepadInputRouter->isActionDownThisFrame(action)) {
                if (gamepadInputRouter->isActionPressedThisFrame(action)) {
                    isTriggered = true;
                } else {
                    *resetTimer = false;
                }
                if (*repeatTimer >= DELAY_TOGGLE_TIME_FIRST) {
                    isTriggered = true;
                    *repeatTimer -= DELAY_TOGGLE_TIME_PERIOD;
                }
            }
            break;
        }
        return isTriggered;
    };

    for (InputAction action : allInputActions()) {
        Duration &repeatTimer = _repeatTimers[action];
        bool resetTimer = true;

        // TODO(pskelton): only worth doing if gamepad is connected
        bool isTriggered = isActionTriggered(action, &repeatTimer, &resetTimer, keyboardController);
        if (!isTriggered && !modernNavigation)
            isTriggered = isActionTriggered(action, &repeatTimer, &resetTimer, gamepadController);

        bool triggeredByController = false;
        if (!isTriggered && modernNavigation && gamepadInputRouter) {
            triggeredByController = isControllerActionTriggered(action, &repeatTimer, &resetTimer);
            isTriggered = triggeredByController;
        }

        if (resetTimer) {
            repeatTimer = gameTimer->dt();
        } else if (repeatTimer < DELAY_TOGGLE_TIME_FIRST) {
            repeatTimer += gameTimer->dt();
        }

        if (isTriggered) {
            if (action == INPUT_ACTION_NEXT_CHAR && gamepadInputRouter)
                gamepadInputRouter->setReverseCycleLatched(triggeredByController && gamepadInputRouter->isReverseCycleDownThisFrame());
            if (isPaused) {
                ProcessPausedAction(action);
            } else {
                ProcessGameplayAction(action, triggeredByController);
            }
        }
    }

    if (modernNavigation && gamepadInputRouter)
        gamepadInputRouter->endFrame();
}

void Io::KeyboardInputHandler::ProcessPausedAction(InputAction action) {
    switch (action) {
    case INPUT_ACTION_NEXT_CHAR:
        // TODO(Nik-RE-dev): why next frame?
        if (current_screen_type != SCREEN_SPELL_BOOK)
            engine->_messageQueue->addMessageNextFrame(UIMSG_CycleCharacters, 0, 0);
        break;
    case INPUT_ACTION_INTERACT:
        if (current_screen_type == SCREEN_GAME || current_screen_type == SCREEN_CHEST)
            engine->_messageQueue->addMessageCurrentFrame(UIMSG_Game_Action, 0, 0);
        if (current_screen_type == SCREEN_NPC_DIALOGUE || current_screen_type == SCREEN_BRANCHLESS_NPC_DIALOG) {
            // engine->_messageQueue->addMessageCurrentFrame(UIMSG_Escape, 0, 0);
        }
        break;
    default:
        break;
    }
}

void Io::KeyboardInputHandler::ProcessGameplayAction(InputAction action, bool fromController) {
    switch (action) {
    case INPUT_ACTION_MOVE_FORWARD:
        if (current_screen_type == SCREEN_GAME)
            PartyMove(pParty->uFlags2 & PARTY_FLAGS_2_RUNNING ? PARTY_RunForward : PARTY_WalkForward);
        break;

    case INPUT_ACTION_MOVE_BACKWARDS:
        if (current_screen_type == SCREEN_GAME)
            PartyMove(pParty->uFlags2 & PARTY_FLAGS_2_RUNNING ? PARTY_RunBackward : PARTY_WalkBackward);
        break;

    case INPUT_ACTION_STRAFE_LEFT:
        if (current_screen_type == SCREEN_GAME)
            PartyStrafe(PARTY_StrafeLeft);
        break;

    case INPUT_ACTION_STRAFE_RIGHT:
        if (current_screen_type == SCREEN_GAME)
            PartyStrafe(PARTY_StrafeRight);
        break;

    case INPUT_ACTION_TURN_LEFT:
        if (current_screen_type == SCREEN_GAME) {
            if (IsTurnStrafingToggled()) {
                if (!PartyStrafe(PARTY_StrafeLeft))
                    break;
            } else {
                pPartyActionQueue->Add(pParty->uFlags2 & PARTY_FLAGS_2_RUNNING ? PARTY_FastTurnLeft : PARTY_TurnLeft);
            }

            if (uCurrentlyLoadedLevelType == LEVEL_OUTDOOR && pWeather->bRenderSnow)
                pWeather->OnPlayerTurn(10);
        }
        break;

    case INPUT_ACTION_TURN_RIGHT:
        if (current_screen_type == SCREEN_GAME) {
            if (IsTurnStrafingToggled()) {
                if (!PartyStrafe(PARTY_StrafeRight))
                    break;
            } else {
                pPartyActionQueue->Add(pParty->uFlags2 & PARTY_FLAGS_2_RUNNING ? PARTY_FastTurnRight : PARTY_TurnRight);
            }

            if (uCurrentlyLoadedLevelType == LEVEL_OUTDOOR && pWeather->bRenderSnow)
                pWeather->OnPlayerTurn(-10);
        }
        break;

    case INPUT_ACTION_JUMP:
        if (current_screen_type == SCREEN_GAME && !pParty->bTurnBasedModeOn)
            pPartyActionQueue->Add(PARTY_Jump);
        break;

    case INPUT_ACTION_YELL:
        if (current_screen_type == SCREEN_GAME && pParty->hasActiveCharacter()) {
            pParty->yell();
            pParty->activeCharacter().playReaction(SPEECH_YELL);
        }
        break;

    case INPUT_ACTION_PASS:
        if (current_screen_type != SCREEN_GAME)
            break;
        if (pParty->bTurnBasedModeOn && pTurnEngine->turn_stage == TE_MOVEMENT) {
            pTurnEngine->flags |= TE_END_MOVEMENT_EARLY;
            break;
        }
        if (pParty->hasActiveCharacter()) {
            if (!pParty->activeCharacter().timeToRecovery) {
                if (!pParty->bTurnBasedModeOn) {
                    pParty->activeCharacter().SetRecoveryTime(
                        debug_non_combat_recovery_mul * flt_debugrecmod3 * pParty->activeCharacter().GetAttackRecoveryTime(false)
                    );
                }
                CastSpellInfoHelpers::cancelSpellCastInProgress();
                pTurnEngine->ApplyPlayerAction();
            }
        }
        break;

    case INPUT_ACTION_TOGGLE_TURN_BASED:
        if (current_screen_type == SCREEN_GAME) {
            if (pParty->bTurnBasedModeOn) {
                if (pTurnEngine->turn_stage == TE_MOVEMENT ||
                    pTurnEngine->pQueue[0].uPackedID.type() == OBJECT_Character) {
                    pParty->bTurnBasedModeOn = false;
                    pTurnEngine->End(true);
                }
            } else {
                pTurnEngine->Start();
                pParty->bTurnBasedModeOn = true;
            }
        }
        break;

    case INPUT_ACTION_QUICK_CAST: {
        if (current_screen_type != SCREEN_GAME)
            break;

        if (pParty->bTurnBasedModeOn && pTurnEngine->turn_stage == TE_MOVEMENT) {
            pTurnEngine->flags |= TE_END_MOVEMENT_EARLY;
            break;
        }

        if (!pParty->hasActiveCharacter())
            break;

        if (pParty->activeCharacter().castableQuickSpell() == SPELL_NONE || engine->IsUnderwater()) {
            engine->_messageQueue->addMessageCurrentFrame(UIMSG_Attack, 0, 0);
        } else {
            // TODO(Nik-RE-dev): why next frame?
            engine->_messageQueue->addMessageNextFrame(UIMSG_CastQuickSpell, 0, 0);
        }

        break;
    }

    case INPUT_ACTION_ATTACK:
        if (current_screen_type != SCREEN_GAME)
            break;

        if (pParty->bTurnBasedModeOn && pTurnEngine->turn_stage == TE_MOVEMENT) {
            pTurnEngine->flags |= TE_END_MOVEMENT_EARLY;
        } else {
            engine->_messageQueue->addMessageCurrentFrame(UIMSG_Attack, 0, 0);
        }
        break;

    case INPUT_ACTION_INTERACT:
        if (current_screen_type == SCREEN_GAME) {
            engine->_messageQueue->addMessageCurrentFrame(UIMSG_Game_Action, 0, 0);
            break;
        }

        if (current_screen_type == SCREEN_NPC_DIALOGUE) {
            engine->_messageQueue->clear();
            engine->_messageQueue->addMessageCurrentFrame(UIMSG_Escape, 0, 0);
        }
        break;

    case INPUT_ACTION_NEXT_CHAR:
        // TODO(Nik-RE-dev): why next frame?
        if (current_screen_type != SCREEN_SPELL_BOOK)
            engine->_messageQueue->addMessageNextFrame(UIMSG_CycleCharacters, 0, 0);
        break;

    case INPUT_ACTION_LOOK_UP:
        pPartyActionQueue->Add(PARTY_LookUp);
        break;

    case INPUT_ACTION_CENTER_VIEW:
        pPartyActionQueue->Add(PARTY_CenterView);
        break;

    case INPUT_ACTION_LOOK_DOWN:
        pPartyActionQueue->Add(PARTY_LookDown);
        break;

    case INPUT_ACTION_FLY_UP:
        if (current_screen_type == SCREEN_GAME)
            pPartyActionQueue->Add(PARTY_FlyUp);
        break;

    case INPUT_ACTION_FLY_LAND:
        if (current_screen_type == SCREEN_GAME)
            pPartyActionQueue->Add(PARTY_Land);
        break;

    case INPUT_ACTION_FLY_DOWN:
        if (current_screen_type == SCREEN_GAME)
            pPartyActionQueue->Add(PARTY_FlyDown);
        break;

    case INPUT_ACTION_ZOOM_IN:
        // engine->_messageQueue->addMessageNextFrame(UIMSG_ClickZoomInBtn, 0, 0);
        break;

    case INPUT_ACTION_ZOOM_OUT:
        // engine->_messageQueue->addMessageNextFrame(UIMSG_ClickZoomOutBtn, 0, 0);
        break;

    case INPUT_ACTION_TOGGLE_ALWAYS_RUN:
        engine->config->settings.AlwaysRun.toggle();
        break;

    case INPUT_ACTION_OPEN_SPELLBOOK:
        if (fromController && current_screen_type == SCREEN_GAME)
            engine->_messageQueue->addMessageCurrentFrame(UIMSG_SpellBookWindow, 0, 0);
        break;

    case INPUT_ACTION_REST:
        if (fromController && current_screen_type == SCREEN_GAME)
            engine->_messageQueue->addMessageCurrentFrame(UIMSG_RestWindow, 0, 0);
        break;

    case INPUT_ACTION_ESCAPE:
        // engine->_messageQueue->addMessageCurrentFrame(UIMSG_Escape, window_SpeakInHouse != 0, 0);
        break;

    case INPUT_ACTION_OPEN_INVENTORY:
        if (current_screen_type == SCREEN_GAME)
            engine->_messageQueue->addMessageNextFrame(UIMSG_OpenInventory, 0, 0);
        break;

    default:
        break;
    }
}

//----- (0042FC4E) --------------------------------------------------------
void Io::KeyboardInputHandler::GenerateInputActions() {
    if (!engine->config->settings.AlwaysRun.value()) {
        if (IsRunKeyToggled()) {
            pParty->uFlags2 |= PARTY_FLAGS_2_RUNNING;
        } else {
            pParty->uFlags2 &= ~PARTY_FLAGS_2_RUNNING;
        }
    } else {
        if (IsRunKeyToggled()) {
            pParty->uFlags2 &= ~PARTY_FLAGS_2_RUNNING;
        } else {
            pParty->uFlags2 |= PARTY_FLAGS_2_RUNNING;
        }
    }

    GenerateActions(gameTimer->isPaused());
}

void Io::KeyboardInputHandler::resetAnalogInput() {
    _analogInput = AnalogInput();
    currentAnalogInput = AnalogInput();
    _lookRemainderYaw = 0.0f;
    _lookRemainderPitch = 0.0f;
    _sprintArmed = false;
    _sprintActive = false;
    _wasMoving = false;
    if (gamepadInputRouter)
        gamepadInputRouter->reset();
}

//----- (00459E5A) --------------------------------------------------------
void Io::KeyboardInputHandler::StartTextInput(TextInputType type, int max_string_len, GUIWindow *window) {
    pPressedKeysBuffer.clear();
    inputType = type;

    this->max_input_string_len = max_string_len;
    this->window = window;

    if (window != nullptr)
        window->keyboard_input_status = WINDOW_INPUT_IN_PROGRESS;
}

void Io::KeyboardInputHandler::EndTextInput() {
    if (window != nullptr) {
        window->keyboard_input_status = WINDOW_INPUT_NONE;
        window = nullptr;
    }

    pPressedKeysBuffer.clear();
    inputType = TEXT_INPUT_NONE;
}

void Io::KeyboardInputHandler::EndTextInput(GUIWindow *window) {
    if (this->window == window)
        EndTextInput();
}

//----- (00459ED1) --------------------------------------------------------
void Io::KeyboardInputHandler::SetWindowInputStatus(WindowInputStatus status) {
    inputType = TEXT_INPUT_NONE;
    if (window)
        window->keyboard_input_status = status;
}

//----- (00459F10) --------------------------------------------------------
bool Io::KeyboardInputHandler::ProcessTextInput(PlatformKey key, int c) {
    if (currently_selected_action_for_binding == INPUT_ACTION_INVALID) {
        if (inputType != TEXT_INPUT_TEXT && inputType != TEXT_INPUT_NUMBER)
            return false;

        if (key == PlatformKey::KEY_BACKSPACE) {
            if (!pPressedKeysBuffer.empty())
                pPressedKeysBuffer.pop_back();
        } else if (key == PlatformKey::KEY_RETURN) {
            SetWindowInputStatus(WINDOW_INPUT_CONFIRMED);
        } else if (key == PlatformKey::KEY_ESCAPE) {
            SetWindowInputStatus(WINDOW_INPUT_NONE);
        } else if (key == PlatformKey::KEY_SPACE && pPressedKeysBuffer.size() < this->max_input_string_len) {
            if (inputType == TEXT_INPUT_TEXT)
                pPressedKeysBuffer.push_back(' ');
        } else if (key == PlatformKey::KEY_CHAR && pPressedKeysBuffer.size() < this->max_input_string_len) {
            if (inputType == TEXT_INPUT_TEXT) {
                pPressedKeysBuffer.push_back(c);
            } else if (inputType == TEXT_INPUT_NUMBER && isdigit(c)) {
                pPressedKeysBuffer.push_back(c);
            }
        }
    } else {
        if (key != PlatformKey::KEY_CHAR) {
            // we're setting key binding in options
            // pPressedKeysBuffer[uNumKeysPressed++] = c;
            // pPressedKeysBuffer[uNumKeysPressed] = 0;
            lastKeyPressed = key;
            SetWindowInputStatus(WINDOW_INPUT_CONFIRMED);
        }
    }
    return true;
}


const std::string &Io::KeyboardInputHandler::GetTextInput() const {
    return pPressedKeysBuffer;
}

void Io::KeyboardInputHandler::SetTextInput(std::string_view text) {
    pPressedKeysBuffer = text;
}

bool Io::KeyboardInputHandler::IsRunKeyToggled() const {
    return keyboardController->isKeyDownThisFrame(PlatformKey::KEY_SHIFT);
}

bool Io::KeyboardInputHandler::IsTurnStrafingToggled() const {
    return keyboardController->isKeyDownThisFrame(PlatformKey::KEY_CONTROL) || mouse->_mouseLook == Io::Mouse::MouseLookState::Enabled;
}

bool Io::KeyboardInputHandler::IsStealingToggled() const {
    return keyboardController->isKeyDownThisFrame(PlatformKey::KEY_CONTROL);
}

bool Io::KeyboardInputHandler::IsTakeAllToggled() const {
    return keyboardController->isKeyDownThisFrame(PlatformKey::KEY_CONTROL);
}

bool Io::KeyboardInputHandler::IsAdventurerBackcycleToggled() {
    if (gamepadInputRouter && gamepadInputRouter->consumeReverseCycleLatch())
        return true;
    return keyboardController->isKeyDownThisFrame(PlatformKey::KEY_SHIFT);
}

bool Io::KeyboardInputHandler::IsSpellBackcycleToggled() const {
    return keyboardController->isKeyDownThisFrame(PlatformKey::KEY_SHIFT);
}

bool Io::KeyboardInputHandler::IsCastOnClickToggled() const {
    return keyboardController->isKeyDownThisFrame(PlatformKey::KEY_SHIFT);
}

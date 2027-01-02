#include "GameFsmBuilder.h"

#include <Engine/Engine.h>
#include <Library/Fsm/FsmBuilder.h>

#include <utility>
#include <memory>

#include "CreditsState.h"
#include "LoadSlotState.h"
#include "LoadStep2State.h"
#include "MainMenuState.h"
#include "StartState.h"

std::unique_ptr<Fsm> GameFsmBuilder::buildFsm(std::string_view startingState) {
    FsmBuilder fsmBuilder;
    _buildStartup(fsmBuilder);
    _buildMainMenu(fsmBuilder);
    auto fsm = fsmBuilder.build(startingState);
    return fsm;
}

void GameFsmBuilder::_buildStartup(FsmBuilder &builder) {
    builder
    .state<StartState>("Start")
        .on("proceed").jumpTo("LoadStep2")

    .state<LoadStep2State>("LoadStep2")
        .on("done").jumpTo("MainMenu");
}

void GameFsmBuilder::_buildMainMenu(FsmBuilder &builder) {
    builder
    .state<MainMenuState>("MainMenu")
        .on("newGame").exitFsm()
        .on("loadGame").jumpTo("LoadSlot")
        .on("quickLoadGame").exitFsm()
        .on("credits").jumpTo("Credits")
        .on("exitGame").exitFsm()

    .state<LoadSlotState>("LoadSlot")
        .on("slotConfirmed").exitFsm()
        .on("back").jumpTo("MainMenu")

    .state<CreditsState>("Credits")
        .on("back").jumpTo("MainMenu");
}

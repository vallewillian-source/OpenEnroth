cmake_minimum_required(VERSION 3.27 FATAL_ERROR)

set(MODS_CAMPAIGN1567_SOURCES
        Campaign1567Rules.cpp
        Stealth.cpp
        Spells.cpp)

set(MODS_CAMPAIGN1567_HEADERS
        Campaign1567Rules.h
        Stealth.h
        Spells.h)

add_library(mods_campaign1567 STATIC ${MODS_CAMPAIGN1567_SOURCES} ${MODS_CAMPAIGN1567_HEADERS})
target_check_style(mods_campaign1567)
target_link_libraries(mods_campaign1567
        PUBLIC
        utility
        engine_mod_hooks)

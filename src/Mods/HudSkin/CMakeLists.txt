cmake_minimum_required(VERSION 3.27 FATAL_ERROR)

set(MODS_HUDSKIN_SOURCES
        HudSkinPackages.cpp)

set(MODS_HUDSKIN_HEADERS
        HudSkinPackages.h)

add_library(mods_hudskin STATIC ${MODS_HUDSKIN_SOURCES} ${MODS_HUDSKIN_HEADERS})
target_check_style(mods_hudskin)
target_link_libraries(mods_hudskin
        PUBLIC
        utility
        library_image
        library_logger
        library_filesystem_interface
        engine_mod_hooks)

cmake_minimum_required(VERSION 3.27 FATAL_ERROR)

set(MODS_MENUSKIN_SOURCES
        MenuSkinPackages.cpp)

set(MODS_MENUSKIN_HEADERS
        MenuSkinPackages.h)

add_library(mods_menuskin STATIC ${MODS_MENUSKIN_SOURCES} ${MODS_MENUSKIN_HEADERS})
target_check_style(mods_menuskin)
target_link_libraries(mods_menuskin
        PUBLIC
        utility
        library_image
        library_logger
        library_filesystem_interface
        engine_mod_hooks)

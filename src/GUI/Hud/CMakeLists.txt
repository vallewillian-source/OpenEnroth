cmake_minimum_required(VERSION 3.27 FATAL_ERROR)

set(GUI_HUD_SOURCES
        HudLayout.cpp
        HudPainter.cpp
        HudSkin.cpp
        StatusPanel.cpp)

set(GUI_HUD_HEADERS
        HudLayout.h
        HudPainter.h
        HudSkin.h
        StatusPanel.h)

add_library(gui_hud STATIC ${GUI_HUD_SOURCES} ${GUI_HUD_HEADERS})
target_check_style(gui_hud)

target_link_libraries(gui_hud
        PUBLIC
        utility
        library_geometry
        library_color
        library_image
        library_logger
        engine_mod_hooks)

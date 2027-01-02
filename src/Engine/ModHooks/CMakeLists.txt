cmake_minimum_required(VERSION 3.27 FATAL_ERROR)

set(ENGINE_MOD_HOOKS_SOURCES
        CampaignRules.cpp)

set(ENGINE_MOD_HOOKS_HEADERS
        BitmapOverride.h
        CampaignRules.h
        GroundDetailSource.h
        HudSkinSource.h
        MenuSkinSource.h
        StaticModelSource.h)

add_library(engine_mod_hooks STATIC ${ENGINE_MOD_HOOKS_SOURCES} ${ENGINE_MOD_HOOKS_HEADERS})
target_link_libraries(engine_mod_hooks PUBLIC library_image library_geometry utility)
target_check_style(engine_mod_hooks)

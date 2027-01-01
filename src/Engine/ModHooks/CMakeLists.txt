cmake_minimum_required(VERSION 3.27 FATAL_ERROR)

set(ENGINE_MOD_HOOKS_SOURCES)

set(ENGINE_MOD_HOOKS_HEADERS
        BitmapOverride.h
        StaticModelSource.h)

add_library(engine_mod_hooks INTERFACE ${ENGINE_MOD_HOOKS_SOURCES} ${ENGINE_MOD_HOOKS_HEADERS})
target_link_libraries(engine_mod_hooks INTERFACE library_image library_geometry utility)
target_check_style(engine_mod_hooks)

cmake_minimum_required(VERSION 3.27 FATAL_ERROR)

set(MODS_MODELS_SOURCES
        GlbReader.cpp
        ModelPackages.cpp)

set(MODS_MODELS_HEADERS
        GlbReader.h
        ModelPackages.h)

add_library(mods_models STATIC ${MODS_MODELS_SOURCES} ${MODS_MODELS_HEADERS})
target_check_style(mods_models)
target_link_libraries(mods_models
        PUBLIC
        utility
        library_geometry
        library_image
        library_json
        library_filesystem_interface
        library_logger
        engine_mod_hooks)

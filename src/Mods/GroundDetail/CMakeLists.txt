cmake_minimum_required(VERSION 3.27 FATAL_ERROR)

set(MODS_GROUND_DETAIL_SOURCES
        GroundDetailPackages.cpp)

set(MODS_GROUND_DETAIL_HEADERS
        GroundDetailPackages.h)

add_library(mods_grounddetail STATIC ${MODS_GROUND_DETAIL_SOURCES} ${MODS_GROUND_DETAIL_HEADERS})
target_check_style(mods_grounddetail)
target_link_libraries(mods_grounddetail
        PUBLIC
        utility
        library_geometry
        library_json
        library_logger
        library_filesystem_interface
        engine_mod_hooks)

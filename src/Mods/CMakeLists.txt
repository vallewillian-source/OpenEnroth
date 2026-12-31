cmake_minimum_required(VERSION 3.27 FATAL_ERROR)

set(MODS_SOURCES
        ModManifest.cpp
        ModPackage.cpp)

set(MODS_HEADERS
        ModConfig.h
        ModManifest.h
        ModPackage.h)

add_library(mods STATIC ${MODS_SOURCES} ${MODS_HEADERS})
target_check_style(mods)
target_link_libraries(mods
        PUBLIC
        utility
        library_config
        library_json
        library_filesystem_interface
        library_logger)

if(OE_BUILD_TESTS)
    set(TEST_MODS_SOURCES
            Tests/ModConfig_ut.cpp
            Tests/ModManifest_ut.cpp
            Tests/ModPackage_ut.cpp)

    add_library(test_mods OBJECT ${TEST_MODS_SOURCES})
    target_link_libraries(test_mods PUBLIC testing_unit mods library_filesystem_memory)

    target_check_style(test_mods)

    target_link_libraries(OpenEnroth_UnitTest PUBLIC test_mods)
endif()

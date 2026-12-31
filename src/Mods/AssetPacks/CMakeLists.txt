cmake_minimum_required(VERSION 3.27 FATAL_ERROR)

set(MODS_ASSET_PACKS_SOURCES
        AssetPackBitmaps.cpp)

set(MODS_ASSET_PACKS_HEADERS
        AssetPackBitmaps.h)

add_library(mods_assetpacks STATIC ${MODS_ASSET_PACKS_SOURCES} ${MODS_ASSET_PACKS_HEADERS})
target_check_style(mods_assetpacks)
target_link_libraries(mods_assetpacks
        PUBLIC
        utility
        library_logger
        library_filesystem_interface
        engine_mod_hooks)

if(OE_BUILD_TESTS)
    set(TEST_MODS_ASSET_PACKS_SOURCES
            Tests/AssetPackBitmaps_ut.cpp)

    add_library(test_mods_assetpacks OBJECT ${TEST_MODS_ASSET_PACKS_SOURCES})
    target_link_libraries(test_mods_assetpacks PUBLIC testing_unit mods_assetpacks library_filesystem_memory)

    target_check_style(test_mods_assetpacks)

    target_link_libraries(OpenEnroth_UnitTest PUBLIC test_mods_assetpacks)
endif()

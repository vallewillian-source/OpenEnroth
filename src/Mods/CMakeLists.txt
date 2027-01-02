cmake_minimum_required(VERSION 3.27 FATAL_ERROR)

add_subdirectory(AssetPacks)
add_subdirectory(Campaign1567)
add_subdirectory(GroundDetail)
add_subdirectory(HudSkin)
add_subdirectory(MenuSkin)
add_subdirectory(Models)

set(MODS_SOURCES
        ModManifest.cpp
        ModPackage.cpp
        ModSystem.cpp)

set(MODS_HEADERS
        ModConfig.h
        ModManifest.h
        ModPackage.h
        ModSystem.h)

add_library(mods STATIC ${MODS_SOURCES} ${MODS_HEADERS})
target_check_style(mods)
target_link_libraries(mods
        PUBLIC
        utility
        library_config
        library_json
        library_filesystem_interface
        library_logger
        engine_mod_hooks
        mods_assetpacks
        mods_campaign1567
        mods_grounddetail
        mods_hudskin
        mods_menuskin
        mods_models)

if(OE_BUILD_TESTS)
    set(TEST_MODS_SOURCES
            Tests/ModConfig_ut.cpp
            Tests/ModManifest_ut.cpp
            Tests/ModPackage_ut.cpp
            Tests/ModSystem_ut.cpp)

    add_library(test_mods OBJECT ${TEST_MODS_SOURCES})
    target_link_libraries(test_mods PUBLIC testing_unit mods library_filesystem_memory)

    target_check_style(test_mods)

    target_link_libraries(OpenEnroth_UnitTest PUBLIC test_mods)
endif()

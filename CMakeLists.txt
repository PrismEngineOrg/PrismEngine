cmake_minimum_required(VERSION 3.20)
project(PrismEngine VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(ENGINE_PLATFORM "Desktop" CACHE STRING "Target platform backend (Desktop, 3DS, Wii)")

# --- Game Customization & Metadata ---
set(PRISM_GAME_NAME "Sandbox" CACHE STRING "Output executable/ROM name")
set(PRISM_GAME_AUTHOR "PrismEngine" CACHE STRING "Game author metadata")
set(PRISM_GAME_SOURCES_DIR "${CMAKE_CURRENT_SOURCE_DIR}/src" CACHE PATH "Directory containing game sources")
set(PRISM_ASSETS_DIR "${CMAKE_CURRENT_SOURCE_DIR}/assets" CACHE PATH "Directory containing game assets")
set(PRISM_METADATA_FILE "${CMAKE_CURRENT_SOURCE_DIR}/meta/metadata.json" CACHE FILEPATH "Path to metadata.json")
set(PRISM_WII_PACKAGE "HBC" CACHE STRING "Wii package format: HBC or WAD")
set(PRISM_3DS_PACKAGE "3DSX" CACHE STRING "3DS package format: 3DSX or CIA")

include("${CMAKE_CURRENT_SOURCE_DIR}/Core/cmake/ParseMetadata.cmake")

# --- Engine Feature Toggles ---
option(PRISM_ENABLE_AUDIO "Enable audio subsystem" ON)
option(PRISM_ENABLE_INPUT "Enable input subsystem" ON)
option(PRISM_ENABLE_SCENE "Enable scene node graph" ON)
option(PRISM_ENABLE_TTF "Enable TrueType font rendering (stb_truetype)" ON)
option(PRISM_ENABLE_SHADERS "Enable shader / HAL material support" ON)
option(PRISM_ENABLE_SYSTEM_LOGS "Enable PrismEngine internal system logs" OFF)

if(PRISM_ENABLE_SYSTEM_LOGS)
    add_compile_definitions(PRISM_ENABLE_SYSTEM_LOGS=1)
endif()

add_subdirectory(Core)

if(ENGINE_PLATFORM STREQUAL "Wii")
    add_subdirectory(Platforms/Wii)
elseif(ENGINE_PLATFORM STREQUAL "3DS")
    add_subdirectory(Platforms/3DS)
elseif(ENGINE_PLATFORM STREQUAL "iOS")
    add_subdirectory(Platforms/iOS)
elseif(ENGINE_PLATFORM STREQUAL "Android")
    add_subdirectory(Platforms/Android)
elseif(ENGINE_PLATFORM STREQUAL "WiiU")
    add_subdirectory(Platforms/WiiU)
elseif(ENGINE_PLATFORM STREQUAL "GameCube")
    add_subdirectory(Platforms/GameCube)
elseif(ENGINE_PLATFORM STREQUAL "Switch")
    add_subdirectory(Platforms/Switch)
elseif(ENGINE_PLATFORM STREQUAL "NDS")
    add_subdirectory(Platforms/NDS)
else()
    add_subdirectory(Platforms/Desktop)
endif()

file(GLOB_RECURSE GAME_SOURCES CONFIGURE_DEPENDS
    "${PRISM_GAME_SOURCES_DIR}/*.cpp"
    "${PRISM_GAME_SOURCES_DIR}/*.h"
)
if(NOT GAME_SOURCES AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/sandbox")
    file(GLOB_RECURSE GAME_SOURCES CONFIGURE_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/sandbox/*.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/sandbox/*.h"
    )
endif()

if(GAME_SOURCES)
    if(ENGINE_PLATFORM STREQUAL "Android")
        add_library(${PRISM_GAME_NAME} SHARED ${GAME_SOURCES})
    else()
        add_executable(${PRISM_GAME_NAME} ${GAME_SOURCES})
    endif()
    target_link_libraries(${PRISM_GAME_NAME} PRIVATE EngineCore EnginePlatform)

    if(ENGINE_PLATFORM STREQUAL "Wii")
        ogc_create_dol(${PRISM_GAME_NAME})
    elseif(ENGINE_PLATFORM STREQUAL "GameCube")
        ogc_create_dol(${PRISM_GAME_NAME})
    elseif(ENGINE_PLATFORM STREQUAL "3DS")
        ctr_create_3dsx(${PRISM_GAME_NAME} ROMFS "${PRISM_ASSETS_DIR}")
    elseif(ENGINE_PLATFORM STREQUAL "NDS")
        nds_create_rom(${PRISM_GAME_NAME} NITROFS "${PRISM_ASSETS_DIR}")
    elseif(ENGINE_PLATFORM STREQUAL "WiiU")
        wut_create_rpx(${PRISM_GAME_NAME})
    elseif(ENGINE_PLATFORM STREQUAL "Switch")
        nx_create_nro(${PRISM_GAME_NAME} ROMFS "${PRISM_ASSETS_DIR}")
    endif()
endif()

# Distribution bundling target (copies executable/dol/3dsx/nds/rpx/nro to dist/<platform>)
add_custom_target(dist ALL
    COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_BINARY_DIR}/../dist/${ENGINE_PLATFORM}"
    COMMENT "Bundling distribution for ${ENGINE_PLATFORM} (${PRISM_GAME_NAME})..."
)
add_dependencies(dist EngineCore EnginePlatform)
if(TARGET ${PRISM_GAME_NAME})
    add_dependencies(dist ${PRISM_GAME_NAME})

    if(ENGINE_PLATFORM STREQUAL "Desktop")
        add_custom_command(TARGET dist POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_directory "${PRISM_ASSETS_DIR}" "${CMAKE_BINARY_DIR}/../dist/Desktop/assets"
            COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:${PRISM_GAME_NAME}>" "${CMAKE_BINARY_DIR}/../dist/Desktop/"
        )
        if(WIN32)
            add_custom_command(TARGET dist POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE_DIR:${PRISM_GAME_NAME}>/SDL3.dll" "${CMAKE_BINARY_DIR}/../dist/Desktop/"
            )
        endif()
elseif(ENGINE_PLATFORM STREQUAL "Wii")
    if(PRISM_WII_PACKAGE STREQUAL "HBC")
        set(_WII_HBC_DIR "${CMAKE_BINARY_DIR}/../dist/Wii/apps/${PRISM_GAME_NAME}")
        file(MAKE_DIRECTORY "${_WII_HBC_DIR}")
        file(WRITE "${_WII_HBC_DIR}/meta.xml"
"<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>
<app version=\"1\">
  <name>${PRISM_META_NAME}</name>
  <coder>${PRISM_GAME_AUTHOR}</coder>
  <version>${PRISM_META_VERSION}</version>
  <short_description>${PRISM_META_SHORT_DESC}</short_description>
  <long_description>${PRISM_META_LONG_DESC}</long_description>
</app>
")
        add_custom_command(TARGET dist POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E make_directory "${_WII_HBC_DIR}"
            COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE_DIR:${PRISM_GAME_NAME}>/${PRISM_GAME_NAME}.dol" "${_WII_HBC_DIR}/boot.dol"
        )
        if(DEFINED PRISM_WII_ICON AND EXISTS "${PRISM_WII_ICON}")
            add_custom_command(TARGET dist POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_if_different "${PRISM_WII_ICON}" "${_WII_HBC_DIR}/icon.png"
            )
        endif()
    else()
        add_custom_command(TARGET dist POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE_DIR:${PRISM_GAME_NAME}>/${PRISM_GAME_NAME}.dol" "${CMAKE_BINARY_DIR}/../dist/Wii/${PRISM_GAME_NAME}.dol"
        )
    endif()
elseif(ENGINE_PLATFORM STREQUAL "GameCube")
    add_custom_command(TARGET dist POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE_DIR:${PRISM_GAME_NAME}>/${PRISM_GAME_NAME}.dol" "${CMAKE_BINARY_DIR}/../dist/GameCube/${PRISM_GAME_NAME}.dol"
    )
elseif(ENGINE_PLATFORM STREQUAL "3DS")
    if(PRISM_3DS_PACKAGE STREQUAL "3DSX")
        set(_3DS_APP_DIR "${CMAKE_BINARY_DIR}/../dist/3DS/3ds/${PRISM_GAME_NAME}")
        add_custom_command(TARGET dist POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E make_directory "${_3DS_APP_DIR}"
            COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE_DIR:${PRISM_GAME_NAME}>/${PRISM_GAME_NAME}.3dsx" "${_3DS_APP_DIR}/${PRISM_GAME_NAME}.3dsx"
        )
    else()
        add_custom_command(TARGET dist POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE_DIR:${PRISM_GAME_NAME}>/${PRISM_GAME_NAME}.3dsx" "${CMAKE_BINARY_DIR}/../dist/3DS/${PRISM_GAME_NAME}.3dsx"
        )
    endif()
elseif(ENGINE_PLATFORM STREQUAL "NDS")
    add_custom_command(TARGET dist POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE_DIR:${PRISM_GAME_NAME}>/${PRISM_GAME_NAME}.nds" "${CMAKE_BINARY_DIR}/../dist/NDS/${PRISM_GAME_NAME}.nds"
    )
elseif(ENGINE_PLATFORM STREQUAL "WiiU")
    add_custom_command(TARGET dist POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE_DIR:${PRISM_GAME_NAME}>/${PRISM_GAME_NAME}.rpx" "${CMAKE_BINARY_DIR}/../dist/WiiU/${PRISM_GAME_NAME}.rpx"
    )
    elseif(ENGINE_PLATFORM STREQUAL "Switch")
        add_custom_command(TARGET dist POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE_DIR:${PRISM_GAME_NAME}>/${PRISM_GAME_NAME}.nro" "${CMAKE_BINARY_DIR}/../dist/Switch/${PRISM_GAME_NAME}.nro"
        )
    endif()
endif()

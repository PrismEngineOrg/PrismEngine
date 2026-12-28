cmake_minimum_required(VERSION 3.20)
project(PrismEngine VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(ENGINE_PLATFORM "Desktop" CACHE STRING "Target platform backend (Desktop, 3DS, Wii)")

# --- Game Customization & Metadata ---
set(PRISM_GAME_NAME "Sandbox" CACHE STRING "Output executable/ROM name")
set(PRISM_GAME_AUTHOR "PrismEngine" CACHE STRING "Game author metadata")
set(PRISM_GAME_SOURCES_DIR "${CMAKE_CURRENT_SOURCE_DIR}/src" CACHE PATH "Directory containing game sources")
set(PRISM_ASSETS_DIR "${CMAKE_CURRENT_SOURCE_DIR}/assets" CACHE PATH "Directory containing game assets")
set(PRISM_METADATA_FILE "${CMAKE_CURRENT_SOURCE_DIR}/meta/metadata.json" CACHE FILEPATH "Path to metadata.json")
set(PRISM_TOOLS_DIR "${CMAKE_CURRENT_SOURCE_DIR}/tools" CACHE PATH "Directory containing bundled platform tools")

include("${CMAKE_CURRENT_SOURCE_DIR}/Core/cmake/ParseMetadata.cmake")
if(EXISTS "${PRISM_METADATA_FILE}")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${PRISM_METADATA_FILE}")
endif()

# --- Engine Feature Toggles ---
option(PRISM_ENABLE_AUDIO "Enable audio subsystem" ON)
option(PRISM_ENABLE_INPUT "Enable input subsystem" ON)
option(PRISM_ENABLE_SCENE "Enable scene node graph" ON)
option(PRISM_ENABLE_TTF "Enable TrueType font rendering (stb_truetype)" ON)
option(PRISM_ENABLE_SHADERS "Enable shader / HAL material support" ON)
option(PRISM_ENABLE_SYSTEM_LOGS "Enable PrismEngine internal system logs" ON)

if(PRISM_ENABLE_SYSTEM_LOGS)
    add_compile_definitions(PRISM_ENABLE_SYSTEM_LOGS=1)
endif()

if(NOT TARGET prism::pasc)
    add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/third_party/pasc" "${CMAKE_CURRENT_BINARY_DIR}/third_party/pasc" EXCLUDE_FROM_ALL)
endif()
include("${CMAKE_CURRENT_SOURCE_DIR}/third_party/pasc/cmake/EmbedPac.cmake")
if(NOT TARGET prism::paa)
    add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/third_party/paa" "${CMAKE_CURRENT_BINARY_DIR}/third_party/paa" EXCLUDE_FROM_ALL)
endif()
if(NOT TARGET prism::pmd)
    add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/third_party/pmd" "${CMAKE_CURRENT_BINARY_DIR}/third_party/pmd" EXCLUDE_FROM_ALL)
endif()
if(NOT TARGET BulletDynamics)
    set(BUILD_BULLET2_DEMOS OFF CACHE BOOL "" FORCE)
    set(BUILD_CPU_DEMOS OFF CACHE BOOL "" FORCE)
    set(BUILD_UNIT_TESTS OFF CACHE BOOL "" FORCE)
    set(BUILD_EXTRAS OFF CACHE BOOL "" FORCE)
    add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/third_party/bullet3" "${CMAKE_CURRENT_BINARY_DIR}/third_party/bullet3" EXCLUDE_FROM_ALL)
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

if(ENGINE_PLATFORM STREQUAL "Android" AND NOT GAME_SOURCES)
    message(FATAL_ERROR
        "Android builds require game source files. Add .cpp or .h files under PRISM_GAME_SOURCES_DIR (${PRISM_GAME_SOURCES_DIR}) before packaging the app.")
endif()

if(GAME_SOURCES)
    if(ENGINE_PLATFORM STREQUAL "Android")
        add_library(${PRISM_GAME_NAME} SHARED ${GAME_SOURCES})
    else()
        add_executable(${PRISM_GAME_NAME} ${GAME_SOURCES})
    endif()
    target_link_libraries(${PRISM_GAME_NAME} PRIVATE EngineCore EnginePlatform)

    # Build-time .pas -> .pac compilation & embedding
    if(EXISTS "${PRISM_ASSETS_DIR}/anims/door.pas")
        file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/generated")
        set(_DOOR_PAC "${CMAKE_CURRENT_BINARY_DIR}/generated/door.pac")
        set(_DOOR_HPP "${CMAKE_CURRENT_BINARY_DIR}/generated/embedded_door_pac.hpp")
        add_custom_command(
            OUTPUT "${_DOOR_PAC}"
            COMMAND $<TARGET_FILE:pasc> compile "${PRISM_ASSETS_DIR}/anims/door.pas" -o "${_DOOR_PAC}" --prefix Chamber
            DEPENDS pasc "${PRISM_ASSETS_DIR}/anims/door.pas"
            COMMENT "Compiling door.pas -> door.pac"
        )
        prism_embed_pac(INPUT "${_DOOR_PAC}" OUTPUT "${_DOOR_HPP}" SYMBOL kEmbeddedDoorPac)
        add_custom_target(generate_game_pacs DEPENDS "${_DOOR_HPP}")
        add_dependencies(${PRISM_GAME_NAME} generate_game_pacs)
        target_include_directories(${PRISM_GAME_NAME} PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated")
    endif()

    if(ENGINE_PLATFORM STREQUAL "Android")
        # Keep JNI entry points in the game's shared library loaded by PrismActivity.
        target_sources(${PRISM_GAME_NAME} PRIVATE
            "${CMAKE_CURRENT_SOURCE_DIR}/Platforms/Android/JniBridge.cpp"
        )
    endif()

    if(ENGINE_PLATFORM STREQUAL "Wii")
        ogc_create_dol(${PRISM_GAME_NAME})
    elseif(ENGINE_PLATFORM STREQUAL "GameCube")
        ogc_create_dol(${PRISM_GAME_NAME})
    elseif(ENGINE_PLATFORM STREQUAL "3DS")
        if(PRISM_3DS_ICON AND EXISTS "${PRISM_3DS_ICON}")
            set(_3DS_ICON_PATH "${PRISM_3DS_ICON}")
        elseif(CTR_DEFAULT_ICON AND EXISTS "${CTR_DEFAULT_ICON}")
            set(_3DS_ICON_PATH "${CTR_DEFAULT_ICON}")
        else()
            message(FATAL_ERROR "No 3DS icon was specified and DevkitPro's default icon was not found")
        endif()

        set(_3DS_SMDH "${CMAKE_CURRENT_BINARY_DIR}/${PRISM_GAME_NAME}.smdh")
        ctr_generate_smdh(OUTPUT "${_3DS_SMDH}"
            NAME "${PRISM_META_NAME}"
            DESCRIPTION "${PRISM_META_SHORT_DESC}"
            AUTHOR "${PRISM_GAME_AUTHOR}"
            ICON "${_3DS_ICON_PATH}"
        )
        ctr_create_3dsx(${PRISM_GAME_NAME} SMDH "${_3DS_SMDH}" ROMFS "${PRISM_ASSETS_DIR}")

        # DevkitPro's bash.exe can be launched without the MSYSTEM/WINDIR
        # variables, so ask the shell runtime as well as checking CMake's host.
        execute_process(COMMAND uname -o
            OUTPUT_VARIABLE _PRISM_HOST_UNAME
            OUTPUT_STRIP_TRAILING_WHITESPACE
            ERROR_QUIET
        )
        string(TOUPPER "${_PRISM_HOST_UNAME}" _PRISM_HOST_UNAME_UPPER)
        if(CMAKE_HOST_WIN32 OR DEFINED ENV{MSYSTEM} OR DEFINED ENV{WINDIR}
                OR CMAKE_HOST_SYSTEM_NAME MATCHES "^(MSYS|MINGW|CYGWIN)$"
                OR _PRISM_HOST_UNAME_UPPER MATCHES "^(MSYS|MINGW|CYGWIN)_")
            set(_PRISM_HOST_TOOLS_DIR "${PRISM_TOOLS_DIR}/windows")
        elseif(CMAKE_HOST_APPLE)
            set(_PRISM_HOST_TOOLS_DIR "${PRISM_TOOLS_DIR}/macos")
        else()
            set(_PRISM_HOST_TOOLS_DIR "${PRISM_TOOLS_DIR}/linux")
        endif()
        set(_PRISM_3DS_TOOL_HINTS
            "${_PRISM_HOST_TOOLS_DIR}"
            "$ENV{DEVKITPRO}/tools/bin"
        )
        find_program(CTR_MAKEROM_EXE NAMES makerom makerom.exe HINTS ${_PRISM_3DS_TOOL_HINTS})
        if(NOT CTR_MAKEROM_EXE)
            message(FATAL_ERROR "Could not find makerom. Checked ${_PRISM_HOST_TOOLS_DIR}, DEVKITPRO/tools/bin, and PATH.")
        endif()

        if(NOT "${PRISM_3DS_UNIQUE_ID}" STREQUAL "")
            set(_3DS_UNIQUE_ID "${PRISM_3DS_UNIQUE_ID}")
            if(NOT _3DS_UNIQUE_ID MATCHES "^0[xX][0-9A-Fa-f]+$")
                message(FATAL_ERROR "platforms.3ds.unique_id must be a hexadecimal value such as 0xF1234")
            endif()
            string(REGEX REPLACE "^0[xX]" "" _3DS_UNIQUE_ID_DIGITS "${_3DS_UNIQUE_ID}")
            string(LENGTH "${_3DS_UNIQUE_ID_DIGITS}" _3DS_UNIQUE_ID_LENGTH)
            if(_3DS_UNIQUE_ID_LENGTH GREATER 5)
                message(FATAL_ERROR "platforms.3ds.unique_id must fit in 20 bits (at most five hexadecimal digits)")
            endif()
        else()
            string(SHA256 _3DS_ID_HASH "${PRISM_META_ID}")
            string(SUBSTRING "${_3DS_ID_HASH}" 0 4 _3DS_ID_SUFFIX)
            string(TOUPPER "${_3DS_ID_SUFFIX}" _3DS_ID_SUFFIX)
            set(_3DS_UNIQUE_ID "0xF${_3DS_ID_SUFFIX}")
        endif()

        if(NOT "${PRISM_3DS_PRODUCT_CODE}" STREQUAL "")
            set(_3DS_PRODUCT_CODE "${PRISM_3DS_PRODUCT_CODE}")
        else()
            string(TOUPPER "${PRISM_GAME_NAME}" _3DS_PRODUCT_SUFFIX)
            string(REGEX REPLACE "[^A-Z0-9]" "" _3DS_PRODUCT_SUFFIX "${_3DS_PRODUCT_SUFFIX}")
            string(SUBSTRING "${_3DS_PRODUCT_SUFFIX}00000" 0 5 _3DS_PRODUCT_SUFFIX)
            set(_3DS_PRODUCT_CODE "CTR-H-${_3DS_PRODUCT_SUFFIX}")
        endif()

        if(NOT PRISM_META_VERSION MATCHES "^([0-9]+)\\.([0-9]+)\\.([0-9]+)$")
            message(FATAL_ERROR "3DS CIA builds require a numeric metadata version in major.minor.micro form (for example 1.2.0); got '${PRISM_META_VERSION}'")
        endif()
        set(_3DS_VERSION_MAJOR "${CMAKE_MATCH_1}")
        set(_3DS_VERSION_MINOR "${CMAKE_MATCH_2}")
        set(_3DS_VERSION_MICRO "${CMAKE_MATCH_3}")

        set(PRISM_META_NAME_RSF "${PRISM_META_NAME}")
        set(PRISM_3DS_PRODUCT_CODE_RSF "${_3DS_PRODUCT_CODE}")
        string(REPLACE "\\" "\\\\" PRISM_META_NAME_RSF "${PRISM_META_NAME_RSF}")
        string(REPLACE "\"" "\\\"" PRISM_META_NAME_RSF "${PRISM_META_NAME_RSF}")
        string(REPLACE "\\" "\\\\" PRISM_3DS_PRODUCT_CODE_RSF "${PRISM_3DS_PRODUCT_CODE_RSF}")
        string(REPLACE "\"" "\\\"" PRISM_3DS_PRODUCT_CODE_RSF "${PRISM_3DS_PRODUCT_CODE_RSF}")
        set(PRISM_3DS_UNIQUE_ID_RSF "${_3DS_UNIQUE_ID}")
        file(RELATIVE_PATH PRISM_3DS_ROMFS_ROOT_RSF
            "${CMAKE_CURRENT_SOURCE_DIR}" "${PRISM_ASSETS_DIR}")
        file(TO_CMAKE_PATH "${PRISM_3DS_ROMFS_ROOT_RSF}" PRISM_3DS_ROMFS_ROOT_RSF)
        string(REPLACE "\\" "\\\\" PRISM_3DS_ROMFS_ROOT_RSF "${PRISM_3DS_ROMFS_ROOT_RSF}")
        string(REPLACE "\"" "\\\"" PRISM_3DS_ROMFS_ROOT_RSF "${PRISM_3DS_ROMFS_ROOT_RSF}")
        configure_file("${CMAKE_CURRENT_SOURCE_DIR}/Platforms/3DS/cia.rsf.in"
            "${CMAKE_CURRENT_BINARY_DIR}/${PRISM_GAME_NAME}.rsf" @ONLY)

        set(_3DS_CIA_OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/${PRISM_GAME_NAME}.cia")
        set(_3DS_CIA_ARGS
            -f cia -o "${_3DS_CIA_OUTPUT}"
            -rsf "${CMAKE_CURRENT_BINARY_DIR}/${PRISM_GAME_NAME}.rsf"
            -target t -exefslogo
            -elf "$<TARGET_FILE:${PRISM_GAME_NAME}>"
            -icon "${_3DS_SMDH}"
            -major "${_3DS_VERSION_MAJOR}"
            -minor "${_3DS_VERSION_MINOR}"
            -micro "${_3DS_VERSION_MICRO}"
        )
        set(_3DS_CIA_DEPENDS "${PRISM_GAME_NAME}" "${_3DS_SMDH}"
            "${CMAKE_CURRENT_BINARY_DIR}/${PRISM_GAME_NAME}.rsf")

        if(PRISM_3DS_BANNER AND PRISM_3DS_BANNER_AUDIO
                AND EXISTS "${PRISM_3DS_BANNER}" AND EXISTS "${PRISM_3DS_BANNER_AUDIO}")
            find_program(CTR_BANNERTOOL_EXE NAMES bannertool bannertool.exe HINTS ${_PRISM_3DS_TOOL_HINTS})
            if(NOT CTR_BANNERTOOL_EXE)
                message(FATAL_ERROR "3DS banner metadata is configured, but bannertool was not found in ${_PRISM_HOST_TOOLS_DIR}, DEVKITPRO/tools/bin, or PATH")
            endif()
            set(_3DS_BANNER_OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/${PRISM_GAME_NAME}.bnr")
            add_custom_command(OUTPUT "${_3DS_BANNER_OUTPUT}"
                COMMAND "${CTR_BANNERTOOL_EXE}" makebanner
                    -i "${PRISM_3DS_BANNER}" -a "${PRISM_3DS_BANNER_AUDIO}"
                    -o "${_3DS_BANNER_OUTPUT}"
                DEPENDS "${PRISM_3DS_BANNER}" "${PRISM_3DS_BANNER_AUDIO}"
                VERBATIM
            )
            list(APPEND _3DS_CIA_ARGS -banner "${_3DS_BANNER_OUTPUT}")
            list(APPEND _3DS_CIA_DEPENDS "${_3DS_BANNER_OUTPUT}")
        elseif(PRISM_3DS_BANNER AND PRISM_3DS_BANNER_AUDIO
                AND NOT EXISTS "${PRISM_3DS_BANNER}" AND NOT EXISTS "${PRISM_3DS_BANNER_AUDIO}")
            message(STATUS "3DS banner artwork paths are templates and do not exist yet; packaging without a banner")
        elseif(PRISM_3DS_BANNER OR PRISM_3DS_BANNER_AUDIO)
            message(FATAL_ERROR "Provide both existing 3DS banner and banner_audio files, or leave both template files absent")
        endif()

        file(GLOB_RECURSE _3DS_ROMFS_FILES CONFIGURE_DEPENDS
            "${PRISM_ASSETS_DIR}/*")
        add_custom_command(OUTPUT "${_3DS_CIA_OUTPUT}"
            COMMAND "${CTR_MAKEROM_EXE}" ${_3DS_CIA_ARGS}
            DEPENDS ${_3DS_CIA_DEPENDS} ${_3DS_ROMFS_FILES}
            WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
            COMMENT "Packaging ${PRISM_GAME_NAME}.cia with assets in RomFS"
            VERBATIM
        )
        add_custom_target(${PRISM_GAME_NAME}_cia DEPENDS "${_3DS_CIA_OUTPUT}")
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
    elseif(ENGINE_PLATFORM STREQUAL "iOS")
        add_custom_command(TARGET dist POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:${PRISM_GAME_NAME}>" "${CMAKE_BINARY_DIR}/../dist/iOS/"
            COMMAND ${CMAKE_COMMAND} -E copy_directory "${PRISM_ASSETS_DIR}" "${CMAKE_BINARY_DIR}/../dist/iOS/assets"
        )
elseif(ENGINE_PLATFORM STREQUAL "Wii")
    set(_WII_DIST_DIR "${CMAKE_BINARY_DIR}/../dist/Wii")
    set(_WII_HBC_DIR "${_WII_DIST_DIR}/apps/${PRISM_GAME_NAME}")
    set(_WII_HBC_ZIP "${_WII_DIST_DIR}/${PRISM_GAME_NAME}.zip")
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
    add_custom_command(TARGET dist POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E tar cf "${_WII_HBC_ZIP}" --format=zip "apps/${PRISM_GAME_NAME}"
        WORKING_DIRECTORY "${_WII_DIST_DIR}"
        COMMENT "Creating Wii Homebrew Channel package ${PRISM_GAME_NAME}.zip"
    )
elseif(ENGINE_PLATFORM STREQUAL "GameCube")
    add_custom_command(TARGET dist POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE_DIR:${PRISM_GAME_NAME}>/${PRISM_GAME_NAME}.dol" "${CMAKE_BINARY_DIR}/../dist/GameCube/${PRISM_GAME_NAME}.dol"
    )
elseif(ENGINE_PLATFORM STREQUAL "3DS")
    set(_3DS_DIST_DIR "${CMAKE_BINARY_DIR}/../dist/3DS")
    set(_3DS_HBL_DIR "${_3DS_DIST_DIR}/3ds/${PRISM_GAME_NAME}")
    add_dependencies(dist ${PRISM_GAME_NAME}_3dsx ${PRISM_GAME_NAME}_cia)
    add_custom_command(TARGET dist POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "${_3DS_HBL_DIR}"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "$<TARGET_FILE_DIR:${PRISM_GAME_NAME}>/${PRISM_GAME_NAME}.3dsx"
            "${_3DS_HBL_DIR}/${PRISM_GAME_NAME}.3dsx"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_BINARY_DIR}/${PRISM_GAME_NAME}.cia"
            "${_3DS_DIST_DIR}/${PRISM_GAME_NAME}.cia"
    )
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

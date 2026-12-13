include(FetchContent)

FetchContent_Declare(
    SDL3_prebuilt
    URL https://github.com/libsdl-org/SDL/releases/download/release-3.2.8/SDL3-devel-3.2.8-mingw.tar.gz
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
FetchContent_MakeAvailable(SDL3_prebuilt)

set(SDL3_ARCH_DIR "${sdl3_prebuilt_SOURCE_DIR}/x86_64-w64-mingw32")

file(GLOB_RECURSE PLATFORM_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/*.h"
)

add_library(EnginePlatform STATIC ${PLATFORM_SOURCES})

target_include_directories(EnginePlatform PUBLIC
    "${SDL3_ARCH_DIR}/include"
)

target_link_libraries(EnginePlatform PUBLIC
    EngineCore
    "${SDL3_ARCH_DIR}/lib/libSDL3.dll.a"
)

add_custom_command(TARGET EnginePlatform POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${SDL3_ARCH_DIR}/bin/SDL3.dll"
        "$<TARGET_FILE_DIR:${PRISM_GAME_NAME}>/SDL3.dll"
)
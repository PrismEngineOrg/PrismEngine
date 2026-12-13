file(GLOB_RECURSE PLATFORM_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/*.h"
)

add_library(EnginePlatform STATIC ${PLATFORM_SOURCES})

target_link_libraries(EnginePlatform PUBLIC
    EngineCore
    asnd fat wiiuse bte ogc m
)

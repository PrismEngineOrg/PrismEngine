include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/EmbedAssets.cmake")

file(GLOB_RECURSE CORE_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/include/*.h"
)

add_library(EngineCore STATIC ${CORE_SOURCES} "${CMAKE_CURRENT_BINARY_DIR}/EmbeddedAssets.cpp")

target_include_directories(EngineCore PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
    "${CMAKE_CURRENT_SOURCE_DIR}/../third_party/bullet3/src"
)

target_link_libraries(EngineCore PUBLIC
    prism::pasc
    prism::paa
    prism::pmd
    BulletDynamics
    BulletCollision
    LinearMath
)

target_compile_definitions(EngineCore PUBLIC
    PRISM_ENABLE_AUDIO=$<BOOL:${PRISM_ENABLE_AUDIO}>
    PRISM_ENABLE_INPUT=$<BOOL:${PRISM_ENABLE_INPUT}>
    PRISM_ENABLE_SCENE=$<BOOL:${PRISM_ENABLE_SCENE}>
    PRISM_ENABLE_TTF=$<BOOL:${PRISM_ENABLE_TTF}>
    PRISM_ENABLE_SHADERS=$<BOOL:${PRISM_ENABLE_SHADERS}>
)

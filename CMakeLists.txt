cmake_minimum_required(VERSION 3.24)

project(AstralBarrage VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(FetchContent)

set(BUILD_EXAMPLES OFF CACHE BOOL "Build raylib examples" FORCE)
set(RAYLIB_VERSION 6.0)
FetchContent_Declare(
    raylib
    URL https://github.com/raysan5/raylib/archive/refs/tags/${RAYLIB_VERSION}.tar.gz
    DOWNLOAD_EXTRACT_TIMESTAMP OFF
)
FetchContent_MakeAvailable(raylib)

FetchContent_Declare(
    pl_mpeg
    URL https://github.com/phoboslab/pl_mpeg/archive/c871f2be022ece7ef4f64230b4fb8e1fb9eb6023.tar.gz
    DOWNLOAD_EXTRACT_TIMESTAMP OFF
)
FetchContent_MakeAvailable(pl_mpeg)

add_executable(AstralBarrage src/main.cpp src/game.cpp src/combat_vfx.cpp)
target_link_libraries(AstralBarrage PRIVATE raylib)
target_include_directories(AstralBarrage PRIVATE ${pl_mpeg_SOURCE_DIR})
if(MSVC)
    target_compile_options(AstralBarrage PRIVATE /utf-8)
endif()

add_executable(AstralBarrageRenderBackground src/background_renderer.cpp)
target_link_libraries(AstralBarrageRenderBackground PRIVATE raylib)

add_custom_target(copy_background
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_CURRENT_SOURCE_DIR}/assets/background/kerr_newman.mpg"
        "$<TARGET_FILE_DIR:AstralBarrage>/assets/background/kerr_newman.mpg"
    VERBATIM
)

add_custom_target(copy_vfx
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_CURRENT_SOURCE_DIR}/assets/vfx/combat.png"
        "$<TARGET_FILE_DIR:AstralBarrage>/assets/vfx/combat.png"
    VERBATIM
)
add_dependencies(AstralBarrage copy_background copy_vfx)

add_custom_target(copy_shaders ALL
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_CURRENT_SOURCE_DIR}/assets/shaders/kerr_newman"
        "$<TARGET_FILE_DIR:AstralBarrageRenderBackground>/assets/shaders/kerr_newman"
    DEPENDS AstralBarrageRenderBackground
    VERBATIM
)

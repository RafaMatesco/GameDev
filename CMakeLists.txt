cmake_minimum_required(VERSION 3.20)
project(ArcaneHeist LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(FetchContent)

# raylib (gráficos, janela, input, áudio)
set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(BUILD_GAMES OFF CACHE BOOL "" FORCE)
FetchContent_Declare(
    raylib
    GIT_REPOSITORY https://github.com/raysan5/raylib.git
    GIT_TAG 5.5
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(raylib)

# ENet (rede UDP leve para player-hosted multiplayer)
FetchContent_Declare(
    enet
    GIT_REPOSITORY https://github.com/lsalzman/enet.git
    GIT_TAG v1.3.18
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(enet)

add_executable(${PROJECT_NAME}
    src/main.cpp
    src/world.cpp
    src/player.cpp
    src/camera.cpp
    src/renderer.cpp
    src/magic.cpp
    src/game.cpp
    src/save.cpp
    src/inventory.cpp
    src/inventory_ui.cpp
    src/net.cpp
    src/audio.cpp
    src/ui.cpp
    src/crash_log.cpp
)

target_include_directories(${PROJECT_NAME} PRIVATE
    ${enet_SOURCE_DIR}/include
)

target_link_libraries(${PROJECT_NAME} PRIVATE
    raylib
    enet
)

if (WIN32)
    target_link_libraries(${PROJECT_NAME} PRIVATE ws2_32 winmm)
endif()

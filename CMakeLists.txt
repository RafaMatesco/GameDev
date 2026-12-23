cmake_minimum_required(VERSION 3.20)
project(ArcaneHeist LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(FetchContent)

# raylib (backend RHI: gráficos OpenGL 3.3, janela, input, áudio miniaudio)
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

# ==============================================================================
# Camada 1: Engine Reutilizável (Dependência estritamente unilateral)
# Não possui visibilidade de include para src/game/ — impossível acoplar ao jogo!
# ==============================================================================
add_library(arcane_engine STATIC
    src/engine/platform/platform_window.cpp
    src/engine/platform/crash_log.cpp
    src/engine/input/input_manager.cpp
    src/engine/servers/asset_manager.cpp
    src/engine/servers/audio_server.cpp
    src/engine/servers/rendering_server.cpp
    src/engine/core/engine_loop.cpp
)

target_include_directories(arcane_engine PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src/engine
)

target_link_libraries(arcane_engine PUBLIC
    raylib
)

# ==============================================================================
# Camada 2: Game Layer (Arcane Heist) — Depende unilateralmente de arcane_engine
# ==============================================================================
add_executable(${PROJECT_NAME}
    src/game/data/game_catalog.cpp
    src/game/data/inventory.cpp
    src/game/data/save.cpp
    src/game/audio/game_audio.cpp
    src/game/world/world.cpp
    src/game/world/camera.cpp
    src/game/systems/player.cpp
    src/game/systems/magic.cpp
    src/game/systems/extraction_state.cpp
    src/game/net/net.cpp
    src/game/rendering/game_scene_view.cpp
    src/game/ui/ui_manager.cpp
    src/game/ui/inventory_ui.cpp
    src/game/ui/hud_and_menus.cpp
    src/game/app/arcane_heist_app.cpp
    src/game/app/main.cpp
)

target_include_directories(${PROJECT_NAME} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${enet_SOURCE_DIR}/include
)

target_link_libraries(${PROJECT_NAME} PRIVATE
    arcane_engine
    raylib
    enet
)

if (WIN32)
    target_link_libraries(${PROJECT_NAME} PRIVATE ws2_32 winmm)
endif()

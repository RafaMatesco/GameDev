cmake_minimum_required(VERSION 3.20)
project(GrimorHeist LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Consome a ArcaneEngine do repositório vizinho sem acoplar lógica de jogo à engine.
set(ARCANE_ENGINE_DIR "R:/Dev/ArcaneEngine" CACHE PATH "Caminho para o repositório ArcaneEngine")
set(ARCANE_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(ARCANE_BUILD_EDITOR OFF CACHE BOOL "" FORCE)
set(ARCANE_BUILD_PLAYER OFF CACHE BOOL "" FORCE)
set(ARCANE_BUILD_CLI OFF CACHE BOOL "" FORCE)

add_subdirectory("${ARCANE_ENGINE_DIR}" "${CMAKE_BINARY_DIR}/arcane_engine_build")

add_library(grimor_heist_core STATIC
    src/audio/game_audio.cpp
    src/data/game_database.cpp
    src/magic/magic_system.cpp
    src/inventory/inventory_system.cpp
    src/progression/save_system.cpp
    src/net/game_session_net.cpp
    src/world/character_rig_manager.cpp
    src/world/vespera_world.cpp
    src/world/world_assets_manager.cpp
    src/ui/game_hud.cpp
    src/app/grimor_heist_app.cpp
)

target_include_directories(grimor_heist_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_link_libraries(grimor_heist_core PUBLIC arcane_engine PRIVATE nlohmann_json::nlohmann_json)

add_executable(grimor_heist src/main.cpp)
target_link_libraries(grimor_heist PRIVATE grimor_heist_core)

enable_testing()
add_executable(grimor_heist_tests tests/grimor_heist_tests.cpp)
target_link_libraries(grimor_heist_tests PRIVATE grimor_heist_core)
add_test(NAME grimor_heist_tests COMMAND grimor_heist_tests)

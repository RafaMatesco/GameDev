cmake_minimum_required(VERSION 3.20)
project(RobRun LANGUAGES C CXX)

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
    src/audio/audio_manager.cpp
    src/data/game_database.cpp
    src/gameplay/desert_macro_sim.cpp
    src/gameplay/role_system.cpp
    src/gameplay/looty_bay_sim.cpp
    src/gameplay/support_nodes_sim.cpp
    src/inventory/inventory_system.cpp
    src/progression/save_system.cpp
    src/world/overworld_grid.cpp
    src/world/rob_run_assets.cpp
    src/world/zone_manager.cpp
    src/ui/ui_font.cpp
    src/ui/overworld_ui.cpp
    src/ui/tactical_map_ui.cpp
    src/ui/product_menus_ui.cpp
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

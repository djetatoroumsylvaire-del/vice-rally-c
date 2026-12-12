cmake_minimum_required(VERSION 3.16)
project(OffroadRush VERSION 1.0.0 LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

if(MSVC)
    add_compile_options(/W4 /utf-8)
else()
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

find_package(SDL3 REQUIRED CONFIG)

# ---- Bibliotheque de logique pure (sans SDL) ------------------------------
add_library(offroad_core STATIC
    src/world.c
    src/car.c
    src/race.c
)
target_include_directories(offroad_core PUBLIC src)

# ---- Bibliotheque SDL (rendu, audio, police) ------------------------------
add_library(offroad_sdl STATIC
    src/render.c
    src/font.c
    src/sfx.c
)
target_include_directories(offroad_sdl PUBLIC src)
target_link_libraries(offroad_sdl PUBLIC SDL3::SDL3 offroad_core)

# ---- Jeu ------------------------------------------------------------------
add_executable(OffroadRush src/main.c)
target_link_libraries(OffroadRush PRIVATE offroad_sdl)

# Windows : copie SDL3.dll (bibliotheque partagee) a cote de l'executable.
if(WIN32 AND TARGET SDL3::SDL3-shared)
    add_custom_command(TARGET OffroadRush POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
                $<TARGET_FILE:SDL3::SDL3-shared>
                $<TARGET_FILE_DIR:OffroadRush>)
endif()

# ---- Tests ----------------------------------------------------------------
enable_testing()
add_executable(test_logic tests/test_logic.c)
target_link_libraries(test_logic PRIVATE offroad_core)
add_test(NAME logic COMMAND test_logic)

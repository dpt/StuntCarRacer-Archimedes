# CMakeLists.txt
#
# Stunt Car Racer for the Archimedes
#
# This builds the game for the computer it runs on. The Makefile builds the
# RISC OS side.

cmake_minimum_required(VERSION 3.20)
project(StuntCarRacer C)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Debug or Release" FORCE)
endif()

set(CMAKE_C_STANDARD 90)
add_compile_options(-Wall -Wextra)
add_compile_options($<$<CONFIG:Debug>:-fsanitize=address,undefined>)
add_link_options($<$<CONFIG:Debug>:-fsanitize=address,undefined>)

set(INCLUDE_DIRS include libraries)

set(ENGINE_SOURCE_FILES
        include/StuntCarRacer/StuntCarRacer.h
        libraries/StuntCarRacer/Engine/Cockpit.c
        libraries/StuntCarRacer/Engine/Cockpit.h
        libraries/StuntCarRacer/Engine/Create.c
        libraries/StuntCarRacer/Engine/Display.h
        libraries/StuntCarRacer/Engine/Fast.c
        libraries/StuntCarRacer/Engine/Fast.h
        libraries/StuntCarRacer/Engine/Game.c
        libraries/StuntCarRacer/Engine/Input.c
        libraries/StuntCarRacer/Engine/Input.h
        libraries/StuntCarRacer/Engine/League.c
        libraries/StuntCarRacer/Engine/League.h
        libraries/StuntCarRacer/Engine/Maths.c
        libraries/StuntCarRacer/Engine/Maths.h
        libraries/StuntCarRacer/Engine/Menu.c
        libraries/StuntCarRacer/Engine/Opponent.c
        libraries/StuntCarRacer/Engine/Opponent.h
        libraries/StuntCarRacer/Engine/Paint.c
        libraries/StuntCarRacer/Engine/Paint.h
        libraries/StuntCarRacer/Engine/Panel.c
        libraries/StuntCarRacer/Engine/Panel.h
        libraries/StuntCarRacer/Engine/Physics.c
        libraries/StuntCarRacer/Engine/Physics.h
        libraries/StuntCarRacer/Engine/Picture.c
        libraries/StuntCarRacer/Engine/Picture.h
        libraries/StuntCarRacer/Engine/Position.c
        libraries/StuntCarRacer/Engine/Position.h
        libraries/StuntCarRacer/Engine/Preview.c
        libraries/StuntCarRacer/Engine/Race.c
        libraries/StuntCarRacer/Engine/Race.h
        libraries/StuntCarRacer/Engine/Save.c
        libraries/StuntCarRacer/Engine/Scene.c
        libraries/StuntCarRacer/Engine/Scene.h
        libraries/StuntCarRacer/Engine/Screens.c
        libraries/StuntCarRacer/Engine/Screens.h
        libraries/StuntCarRacer/Engine/Sound.c
        libraries/StuntCarRacer/Engine/State.h
        libraries/StuntCarRacer/Engine/Track.c
        libraries/StuntCarRacer/Engine/Track.h)

find_package(SDL3 REQUIRED)
add_executable(StuntCarRacer apps/sdl3/Main.c ${ENGINE_SOURCE_FILES})
target_include_directories(StuntCarRacer PRIVATE ${INCLUDE_DIRS})
target_link_libraries(StuntCarRacer PRIVATE SDL3::SDL3)

# ---- Tests --------------------------------------------------------------
# These need the original program; docs/testing.md says how to make it ready.

add_custom_target(check
  COMMAND Tests/run.sh
  WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
  USES_TERMINAL)

# ---- Formatting ---------------------------------------------------------

find_program(CLANG_FORMAT clang-format)
if(CLANG_FORMAT)
  # State.h is aligned by hand: clang-format cannot align fields or macros
  # that have comments or blank lines between them.
  set(FORMAT_FILES ${ENGINE_SOURCE_FILES} apps/sdl3/Main.c
      apps/riscos/Data.c apps/riscos/Data.h apps/riscos/Main.c
      apps/riscos/Sound.c apps/riscos/Sound.h)
  list(REMOVE_ITEM FORMAT_FILES libraries/StuntCarRacer/Engine/State.h)
  set(SIGNATURE_SOURCE_FILES ${FORMAT_FILES})
  list(FILTER SIGNATURE_SOURCE_FILES INCLUDE REGEX "\\.c$")
  # clang-format cannot align a signature against the prologue above it, so
  # format_all.py runs afterwards.
  add_custom_target(format
    COMMAND ${CLANG_FORMAT} -i ${FORMAT_FILES}
    COMMAND python3 ${CMAKE_SOURCE_DIR}/scripts/format_all.py --fix
            ${SIGNATURE_SOURCE_FILES}
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
    COMMENT "Formatting sources with clang-format"
    VERBATIM)
endif()

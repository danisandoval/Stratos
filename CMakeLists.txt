cmake_minimum_required(VERSION 3.25)
project(Stratos LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT WIN32)
  message(FATAL_ERROR "Stratos targets Windows PC (CLAUDE.md).")
endif()

# Static C/C++ runtime (/MT), set before any target so fetched dependencies build with it too: stratos.exe
# runs without the Visual C++ redistributable (week-1 item: owner one-click portable build).
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# Debug information in every build, so crash reports (src/core/crash.cpp) name functions and lines.
if(MSVC)
  add_compile_options($<$<COMPILE_LANGUAGE:C,CXX>:/Zi>)
  add_link_options(/DEBUG /OPT:REF /OPT:ICF)
endif()

list(APPEND CMAKE_MODULE_PATH "${CMAKE_SOURCE_DIR}/cmake")
include(StratosCompilerRules)
include(Libchdr)
include(Sdl3)

enable_testing()

add_subdirectory(src/core)
add_subdirectory(src/cd)
add_subdirectory(src/snd)
add_subdirectory(src/sat)
add_subdirectory(src/game)
add_subdirectory(src/rhi)
add_subdirectory(src/gfx)
add_subdirectory(src/host)
add_subdirectory(src/app)
add_subdirectory(tests)

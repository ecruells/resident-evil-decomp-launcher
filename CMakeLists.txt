cmake_minimum_required(VERSION 3.21)
project(ResidentEvilDecompLauncher VERSION 0.2.0 LANGUAGES C CXX)  # x-release-please-version

# Resident Evil Decomp Launcher: installs the game build and its assets, starts
# the game and edits its settings. Three targets:
#
#   relauncher_core   the asset importers (C++17, no Qt)
#   relauncher_cli    headless driver over the core, and its self-test
#   relauncher        the Qt Quick application
#
# See README.md for the build commands.

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(BUILD_LAUNCHER_GUI "Build the Qt Quick application" ON)

# --- libchdr (compressed disc images; also provides miniz for .zip) ---------
# libchdr builds its copy without the archive functions; made here first, with
# them, it is the one copy both use.
add_library(miniz STATIC third_party/libchdr/deps/miniz-3.1.2/miniz.c)
target_include_directories(miniz PUBLIC third_party/libchdr/deps/miniz-3.1.2)
set(CHDR_WANT_TESTS OFF CACHE BOOL "" FORCE)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
add_subdirectory(third_party/libchdr EXCLUDE_FROM_ALL)

# --- core -------------------------------------------------------------------
file(GLOB CORE_SOURCES CONFIGURE_DEPENDS
     "${CMAKE_CURRENT_SOURCE_DIR}/src/core/*.cpp"
     "${CMAKE_CURRENT_SOURCE_DIR}/src/core/*.h")
# src/shared holds verbatim copies of game sources: the text codec, the texture
# hash and the WebP and Vorbis decoders have to agree with the game's bit for bit.
# tools/sync_shared.py refreshes and checks them.
add_library(relauncher_core STATIC ${CORE_SOURCES}
            "${CMAKE_CURRENT_SOURCE_DIR}/src/shared/game/LocaleTextCodec.cpp")
target_include_directories(relauncher_core
    PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src"
    PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src/shared"
            "${CMAKE_CURRENT_SOURCE_DIR}/src/shared/third_party")
target_link_libraries(relauncher_core PRIVATE chdr-static miniz)
target_compile_features(relauncher_core PUBLIC cxx_std_17)
find_package(Threads REQUIRED)
target_link_libraries(relauncher_core PUBLIC Threads::Threads)
if(WIN32)
    target_link_libraries(relauncher_core PUBLIC winmm)   # PadReader, PlaySound
endif()
if(MSVC)
    target_compile_options(relauncher_core PRIVATE /W3 /utf-8 /MP)
    target_compile_definitions(relauncher_core PUBLIC _CRT_SECURE_NO_WARNINGS NOMINMAX)
else()
    target_compile_options(relauncher_core PRIVATE -Wall -Wextra)
endif()

# --- headless driver ----------------------------------------------------------
add_executable(relauncher_cli src/cli/main.cpp src/cli/tests.cpp)
target_link_libraries(relauncher_cli PRIVATE relauncher_core)
if(MSVC)
    target_compile_options(relauncher_cli PRIVATE /W3 /utf-8)
    # UTF-8 as the process code page: paths are UTF-8 std::strings throughout.
    target_sources(relauncher_cli PRIVATE packaging/windows/utf8.manifest)
endif()

include(CTest)
if(BUILD_TESTING)
    add_test(NAME core_selftest COMMAND relauncher_cli selftest)
endif()

if(BUILD_LAUNCHER_GUI)
    add_subdirectory(src/app)
endif()

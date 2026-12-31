cmake_minimum_required(VERSION 3.26)

project(boulderbuddies VERSION 0.0.1 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# CMake's MSVC default adds /EHsc; strip it so our own /EHs-c- (no exceptions,
# see docs/project-description.md "Code style") isn't overridden on the command line.
if(MSVC)
    string(REPLACE "/EHsc" "" CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}")
endif()

# Build the C/C++ runtime into the exe and the SDL DLLs, so players don't need the
# Visual C++ redistributable. Set before the dependencies, which have to follow it; the
# policy default is for those that ask for a CMake too old to know this variable.
set(CMAKE_POLICY_DEFAULT_CMP0091 NEW)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# =============================================================================
# Dependencies -- fetched at pinned versions during configure, so a fresh clone
# builds with nothing but Visual Studio, CMake and LLVM installed. (No
# SDL3_image: SDL 3.4 loads PNG itself, and that's all pixel art needs.)
# =============================================================================
include(FetchContent)

set(SDL_SHARED ON CACHE BOOL "" FORCE)
set(SDL_STATIC OFF CACHE BOOL "" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)

FetchContent_Declare(SDL3
    GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
    GIT_TAG        release-3.4.22
    GIT_SHALLOW    TRUE
    EXCLUDE_FROM_ALL
)
FetchContent_MakeAvailable(SDL3)

# SDL3_mixer, built only with the decoders that need no third-party libraries
# (WAV, MP3 via dr_mp3, Ogg Vorbis via stb_vorbis, FLAC via dr_flac), so nothing
# else has to be downloaded or shipped.
set(SDLMIXER_VENDORED OFF CACHE BOOL "" FORCE)
set(SDLMIXER_INSTALL OFF CACHE BOOL "" FORCE)
set(SDLMIXER_TESTS OFF CACHE BOOL "" FORCE)
set(SDLMIXER_EXAMPLES OFF CACHE BOOL "" FORCE)
set(SDLMIXER_FLAC_LIBFLAC OFF CACHE BOOL "" FORCE)
set(SDLMIXER_GME OFF CACHE BOOL "" FORCE)
set(SDLMIXER_MOD OFF CACHE BOOL "" FORCE)
set(SDLMIXER_MP3_MPG123 OFF CACHE BOOL "" FORCE)
set(SDLMIXER_MIDI OFF CACHE BOOL "" FORCE)
set(SDLMIXER_OPUS OFF CACHE BOOL "" FORCE)
set(SDLMIXER_VORBIS_VORBISFILE OFF CACHE BOOL "" FORCE)
set(SDLMIXER_WAVPACK OFF CACHE BOOL "" FORCE)

FetchContent_Declare(SDL3_mixer
    GIT_REPOSITORY https://github.com/libsdl-org/SDL_mixer.git
    GIT_TAG        release-3.2.6
    GIT_SHALLOW    TRUE
    EXCLUDE_FROM_ALL
)
FetchContent_MakeAvailable(SDL3_mixer)

# SDL3_ttf for the menu and HUD font, with its own copy of FreeType (and nothing
# else: no HarfBuzz shaping, no colour emoji), so nothing else has to be
# downloaded or shipped.
set(SDLTTF_VENDORED ON CACHE BOOL "" FORCE)
set(SDLTTF_HARFBUZZ OFF CACHE BOOL "" FORCE)
set(SDLTTF_PLUTOSVG OFF CACHE BOOL "" FORCE)
set(SDLTTF_INSTALL OFF CACHE BOOL "" FORCE)
set(SDLTTF_SAMPLES OFF CACHE BOOL "" FORCE)

FetchContent_Declare(SDL3_ttf
    GIT_REPOSITORY https://github.com/libsdl-org/SDL_ttf.git
    GIT_TAG        release-3.2.2
    GIT_SHALLOW    TRUE
    GIT_SUBMODULES external/freetype
    EXCLUDE_FROM_ALL
)
FetchContent_MakeAvailable(SDL3_ttf)

# =============================================================================
# Shared compile settings for every target of ours (not SDL's): warnings, no
# exceptions (see docs/project-description.md "Code style"), UTF-8 sources.
# =============================================================================
add_library(bb_options INTERFACE)
if(MSVC)
    target_compile_options(bb_options INTERFACE
        /W4
        /EHs-c-
        /utf-8
        $<$<CONFIG:Release>:/O2>
    )
    # _HAS_EXCEPTIONS=0 makes the MSVC STL agree with /EHs-c- instead of warning
    # about unwind semantics in every header that has a try block.
    target_compile_definitions(bb_options INTERFACE
        _HAS_EXCEPTIONS=0
        _CRT_SECURE_NO_WARNINGS
    )
endif()

set(OUTPUT_DIR "${CMAKE_BINARY_DIR}/bin/$<CONFIG>")

# =============================================================================
# Source groups -- organized by layer (see docs/project-description.md,
# "Architecture"). sim/ never sees SDL; platform/ is the only layer that talks
# to SDL directly besides the game's main loop.
# =============================================================================

# The deterministic simulation: pure C++, no SDL, no wall-clock time. A static
# library, so the game, the levelcheck tool and the tests all run the same code.
set(SIM_SOURCES
    src/sim/playerinput.h
    src/sim/simconstants.h
    src/sim/tiles.h
    src/sim/level.h
    src/sim/level.cpp
    src/sim/leveledit.h
    src/sim/leveledit.cpp
    src/sim/levelfill.h
    src/sim/levelfill.cpp
    src/sim/world.h
    src/sim/world.cpp
    src/sim/replay.h
    src/sim/replay.cpp
)

add_library(bb_sim STATIC ${SIM_SOURCES})
target_include_directories(bb_sim PUBLIC src/sim)
target_link_libraries(bb_sim PRIVATE bb_options)
source_group(TREE "${CMAKE_SOURCE_DIR}/src" FILES ${SIM_SOURCES})

# SDL3 wrappers: window/renderer setup, joystick/keyboard input, textures, music
# and sound.
set(PLATFORM_SOURCES
    src/platform/video.h
    src/platform/video.cpp
    src/platform/inputmanager.h
    src/platform/inputmanager.cpp
    src/platform/texture.h
    src/platform/texture.cpp
    src/platform/audio.h
    src/platform/audio.cpp
)

# The app: main loop, screen flow (menus, level select, playing), fixed timestep +
# render interpolation, camera, tileset, settings, and the UI drawing helpers.
set(GAME_SOURCES
    src/game/main.cpp
    src/game/app.h
    src/game/app.cpp
    src/game/playscreen.h
    src/game/playscreen.cpp
    src/game/playeranim.h
    src/game/playeranim.cpp
    src/game/menucave.h
    src/game/menucave.cpp
    src/game/menustage.h
    src/game/menustage.cpp
    src/game/enemyanim.h
    src/game/enemyanim.cpp
    src/game/tileanim.h
    src/game/tileanim.cpp
    src/game/camera.h
    src/game/camera.cpp
    src/game/tileset.h
    src/game/tileset.cpp
    src/game/levellist.h
    src/game/levellist.cpp
    src/game/language.h
    src/game/language.cpp
    src/game/menu.h
    src/game/menu.cpp
    src/game/helpscreen.h
    src/game/helpscreen.cpp
    src/game/text.h
    src/game/text.cpp
    src/game/palette.h
    src/game/highscores.h
    src/game/highscores.cpp
    src/game/highscorescreen.h
    src/game/highscorescreen.cpp
    src/game/nameentry.h
    src/game/nameentry.cpp
    src/game/textfile.h
    src/game/textfile.cpp
    src/game/settings.h
    src/game/settings.cpp
    src/game/sounds.h
    src/game/sounds.cpp
    src/game/layout.h
    src/game/cracktro.h
    src/game/cracktro.cpp
    src/game/scrolltext.h
    src/game/scrolltext.cpp
)

# The level editor, a screen of the game.
set(EDITOR_SOURCES
    src/editor/editor.h
    src/editor/editor.cpp
)

set(BOULDERBUDDIES_SOURCES
    ${PLATFORM_SOURCES}
    ${GAME_SOURCES}
    ${EDITOR_SOURCES}
)

add_executable(${PROJECT_NAME} WIN32 ${BOULDERBUDDIES_SOURCES})
set_target_properties(${PROJECT_NAME} PROPERTIES OUTPUT_NAME BoulderBuddies)
target_include_directories(${PROJECT_NAME} PRIVATE src/platform src/game src/editor)
target_link_libraries(${PROJECT_NAME} PRIVATE bb_options bb_sim SDL3::SDL3 SDL3_mixer::SDL3_mixer SDL3_ttf::SDL3_ttf)
# The version from project() at the top, so there is only one place to change it.
target_compile_definitions(${PROJECT_NAME} PRIVATE BB_VERSION="${PROJECT_VERSION}")

source_group(TREE "${CMAKE_SOURCE_DIR}/src" FILES ${BOULDERBUDDIES_SOURCES})

set_target_properties(${PROJECT_NAME} PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${OUTPUT_DIR}"
    VS_DEBUGGER_WORKING_DIRECTORY "${OUTPUT_DIR}"
)

# The game is a portable folder (exe + SDL DLLs side by side), so mirror that
# layout in the build output: copy every runtime DLL next to the exe.
add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        $<TARGET_RUNTIME_DLLS:${PROJECT_NAME}> $<TARGET_FILE_DIR:${PROJECT_NAME}>
    COMMAND_EXPAND_LISTS
)

# The game loads its assets from an assets/ folder next to the exe, so the build
# output gets a copy as well. The levels are cleared first, so a level that was
# removed or renamed doesn't linger in the level list.
add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E rm -rf "$<TARGET_FILE_DIR:${PROJECT_NAME}>/assets/levels"
    COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different
        "${CMAKE_SOURCE_DIR}/assets" "$<TARGET_FILE_DIR:${PROJECT_NAME}>/assets"
)

# cmake --install build --config Release --prefix <dir> produces the portable
# BoulderBuddies/ folder described in the design doc.
install(TARGETS ${PROJECT_NAME} RUNTIME DESTINATION .)
install(FILES $<TARGET_RUNTIME_DLLS:${PROJECT_NAME}> DESTINATION .)
install(DIRECTORY assets DESTINATION .)
# The MIT licence asks for its text to travel with every copy of the game.
install(FILES LICENSE DESTINATION .)
# So do the licences of the libraries and fonts that are shipped with it.
install(FILES THIRD-PARTY.txt DESTINATION .)

# =============================================================================
# levelcheck -- the command-line level validator (src/tools). A developer tool,
# so it is built next to the game but not shipped with it.
#   build\bin\Release\levelcheck.exe assets\levels
# =============================================================================
add_executable(levelcheck src/tools/levelcheck.cpp)
target_link_libraries(levelcheck PRIVATE bb_options bb_sim)
set_target_properties(levelcheck PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${OUTPUT_DIR}")

# =============================================================================
# Tests -- simulation tests (tests/, no SDL) plus a levelcheck run over every
# shipped level. Run with test.bat, or: ctest --test-dir build -C Release
# =============================================================================
set(TEST_SOURCES
    tests/test.h
    tests/testmain.cpp
    tests/leveltests.cpp
    tests/leveledittests.cpp
    tests/levelfilltests.cpp
    tests/worldtests.cpp
    tests/replaytests.cpp
    tests/highscoretests.cpp
    tests/scrolltexttests.cpp
    tests/dwarftests.cpp
    src/game/scrolltext.h
    src/game/scrolltext.cpp
    src/game/highscores.h
    src/game/highscores.cpp
    src/game/nameentry.h
    src/game/nameentry.cpp
    src/game/textfile.h
    src/game/textfile.cpp
)
add_executable(bb_tests ${TEST_SOURCES})
target_include_directories(bb_tests PRIVATE tests src/game)
target_link_libraries(bb_tests PRIVATE bb_options bb_sim)
set_target_properties(bb_tests PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${OUTPUT_DIR}")
source_group(TREE "${CMAKE_SOURCE_DIR}" FILES ${TEST_SOURCES})

enable_testing()
add_test(NAME sim COMMAND bb_tests)
add_test(NAME levels COMMAND levelcheck "${CMAKE_SOURCE_DIR}/assets/levels")

# =============================================================================
# format -- reformats every source/header file under src/ and tests/ in-place via
# clang-format, using this repo's .clang-format. Not part of the default
# build; run explicitly:
#   cmake --build build --target format
# =============================================================================
find_program(CLANG_FORMAT_EXE
    NAMES clang-format
    PATHS
        "$ENV{ProgramFiles}/LLVM/bin"
        "$ENV{ProgramFiles}/Microsoft Visual Studio/2022/Community/VC/Tools/Llvm/bin"
        "$ENV{ProgramFiles}/Microsoft Visual Studio/2022/Professional/VC/Tools/Llvm/bin"
        "$ENV{ProgramFiles}/Microsoft Visual Studio/2022/Enterprise/VC/Tools/Llvm/bin"
)
if(CLANG_FORMAT_EXE)
    file(GLOB_RECURSE ALL_SOURCE_FILES CONFIGURE_DEPENDS
        "${CMAKE_SOURCE_DIR}/src/*.h"
        "${CMAKE_SOURCE_DIR}/src/*.cpp"
        "${CMAKE_SOURCE_DIR}/tests/*.h"
        "${CMAKE_SOURCE_DIR}/tests/*.cpp"
    )
    add_custom_target(format
        COMMAND "${CLANG_FORMAT_EXE}" -i --style=file ${ALL_SOURCE_FILES}
        WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
        COMMENT "Formatting all source files with clang-format"
        VERBATIM
    )
else()
    message(STATUS "clang-format not found; 'format' target not available")
endif()

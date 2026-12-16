cmake_minimum_required(VERSION 3.20)
project(annadronemode VERSION 1.2.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

# The platform (fh2mod_platform, DWrite.dll, and fh2mod_api): the submodule, or another checkout of it
# (-DDRONEMODE_PLATFORM=...). Fast & Furious needs its API 13 (fh2mod.h's game()); with an older one Drone Mode is FH2's alone.
set(DRONEMODE_PLATFORM "${CMAKE_SOURCE_DIR}/platform" CACHE PATH "The FH2 Mod Platform's source")
add_subdirectory(${DRONEMODE_PLATFORM} platform)

add_library(annadronemode SHARED src/dronemode.cpp src/helpbar.cpp src/gameicons.cpp src/gamefont.cpp src/lang.cpp src/game.cpp
            ${DRONEMODE_PLATFORM}/third_party/minhook/src/hde/hde64.c)
# HDE (MinHook's, BSD 2-Clause): game.cpp's instruction-by-instruction check in Fast & Furious
set_source_files_properties(${DRONEMODE_PLATFORM}/third_party/minhook/src/hde/hde64.c PROPERTIES COMPILE_OPTIONS "$<$<NOT:$<BOOL:${MSVC}>>:-w>")
target_include_directories(annadronemode PRIVATE include ${DRONEMODE_PLATFORM}/third_party/minhook/src)   # fh2anna.h, from FH2 ANNA
target_link_libraries(annadronemode PRIVATE fh2mod_api user32 gdi32 gdiplus)
set_target_properties(annadronemode PROPERTIES OUTPUT_NAME ANNADroneMode PREFIX "")
target_compile_definitions(annadronemode PRIVATE DRONEMODE_VERSION="${PROJECT_VERSION}"
                           _WIN32_WINNT=0x0A00 WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE)
if(MSVC)
    target_compile_options(annadronemode PRIVATE /W4 /utf-8)
else()
    # -fms-extensions: __try/__except around the calls into the game's code.
    target_compile_options(annadronemode PRIVATE -Wall -Wextra -fms-extensions -O2)
    target_link_options(annadronemode PRIVATE -static -s)
endif()

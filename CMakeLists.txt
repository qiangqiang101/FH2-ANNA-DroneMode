cmake_minimum_required(VERSION 3.20)
project(annadronemode VERSION 1.1.1 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

add_subdirectory(platform)   # fh2mod_platform (DWrite.dll) and fh2mod_api

add_library(annadronemode SHARED src/dronemode.cpp src/helpbar.cpp src/gameicons.cpp src/gamefont.cpp src/lang.cpp)
target_include_directories(annadronemode PRIVATE include)   # fh2anna.h, from FH2 ANNA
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

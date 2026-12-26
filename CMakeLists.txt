cmake_minimum_required(VERSION 3.16)
project(ProjectS11 C)

#   cmake -S . -B build/port
#   cmake --build build/port
#
# Builds the port: the game (game/) on SDL3 (port/). The byte match with the original is in decomp/ and has its own
# tools (BUILDING.md).

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
	set(CMAKE_BUILD_TYPE Release)
endif()
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

option(PS11_STATIC_SDL3 "Always build SDL3 from source and link it in (release builds)" OFF)

# SDL3: the installed one, or downloaded and built in if there is none
if(NOT ANDROID AND NOT PS11_STATIC_SDL3)
	find_package(SDL3 CONFIG QUIET)
endif()
if(NOT TARGET SDL3::SDL3)
	message(STATUS "Fetching SDL3 release-3.2.20")
	include(FetchContent)
	if(ANDROID)
		# SDL's Java part loads libSDL3.so and libmain.so
		set(SDL_SHARED ON CACHE BOOL "" FORCE)
		set(SDL_STATIC OFF CACHE BOOL "" FORCE)
	else()
		set(SDL_SHARED OFF CACHE BOOL "" FORCE)
		set(SDL_STATIC ON CACHE BOOL "" FORCE)
	endif()
	set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
	FetchContent_Declare(SDL3 GIT_REPOSITORY https://github.com/libsdl-org/SDL.git GIT_TAG release-3.2.20 GIT_SHALLOW TRUE)
	FetchContent_MakeAvailable(SDL3)
endif()

set(SOURCES
	game/bomb.c game/bosses.c game/collisions.c game/enemies.c game/input.c game/level.c game/lines.c game/load.c
	game/main.c game/menus.c game/miniboss.c game/objects.c game/screens.c game/script.c game/ship.c game/sound.c
	game/spawn.c game/states.c game/story.c game/video.c
	port/ask.c port/hw.c port/input.c port/log.c port/main.c port/menu.c port/mouse.c port/note.c port/options.c
	port/pace.c port/picture.c port/rom.c port/settings.c port/smooth.c port/state.c port/tone.c port/touch.c)

if(ANDROID)
	add_library(ps11 SHARED ${SOURCES})
	set_target_properties(ps11 PROPERTIES OUTPUT_NAME main)
	# Android 15 and later can have memory pages of 16 KB
	target_link_options(ps11 PRIVATE -Wl,-z,max-page-size=16384)
else()
	add_executable(ps11 WIN32 ${SOURCES})
	set_target_properties(ps11 PROPERTIES OUTPUT_NAME ProjectS11)
	if(WIN32)
		enable_language(RC)
		target_sources(ps11 PRIVATE res/ps11.rc)
	endif()
endif()

file(STRINGS VERSION PORT_VERSION LIMIT_COUNT 1)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS VERSION)
target_compile_definitions(ps11 PRIVATE PORT_VERSION="${PORT_VERSION}")
target_link_libraries(ps11 PRIVATE SDL3::SDL3)

if(MSVC)
	target_compile_options(ps11 PRIVATE /W3 /wd4244 /wd4267 /wd4305)
	target_compile_definitions(ps11 PRIVATE _CRT_SECURE_NO_WARNINGS)
else()
	# words of the game's memory are read as bytes too
	target_compile_options(ps11 PRIVATE -Wall -Wextra -fno-strict-aliasing)
	if(NOT WIN32)
		target_link_libraries(ps11 PRIVATE m)
	endif()
endif()
if(MINGW)
	target_link_options(ps11 PRIVATE -static)
endif()

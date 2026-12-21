# 첫 플레이어블 작업대 (plans/first-playable.md 작업 3~). 원본 SDL을 쓴다(markedRange 패치 적용 안 함).
cmake_minimum_required(VERSION 3.24)
project(nnc_app LANGUAGES C CXX OBJCXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_DEPLOYMENT_TARGET 13.0)

# 스파이크가 이미 받은 SDL 소스가 있으면 그것을 쓴다(같은 태그, 내려받기 3분 절약)
set(_spike_deps ${CMAKE_CURRENT_SOURCE_DIR}/../spike/build/_deps)
if(EXISTS ${_spike_deps}/sdl3-src AND NOT DEFINED FETCHCONTENT_SOURCE_DIR_SDL3)
  set(FETCHCONTENT_SOURCE_DIR_SDL3 ${_spike_deps}/sdl3-src)
endif()
if(EXISTS ${_spike_deps}/sdl3_ttf-src AND NOT DEFINED FETCHCONTENT_SOURCE_DIR_SDL3_TTF)
  set(FETCHCONTENT_SOURCE_DIR_SDL3_TTF ${_spike_deps}/sdl3_ttf-src)
endif()

include(FetchContent)
set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
FetchContent_Declare(SDL3 GIT_REPOSITORY https://github.com/libsdl-org/SDL.git GIT_TAG release-3.4.20 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(SDL3)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
set(SDLTTF_VENDORED ON CACHE BOOL "" FORCE)
set(SDLTTF_HARFBUZZ ON CACHE BOOL "" FORCE)
set(SDLTTF_PLUTOSVG OFF CACHE BOOL "" FORCE)
set(SDLTTF_SAMPLES OFF CACHE BOOL "" FORCE)
FetchContent_Declare(SDL3_ttf GIT_REPOSITORY https://github.com/libsdl-org/SDL_ttf.git GIT_TAG release-3.2.2 GIT_SHALLOW TRUE
  GIT_SUBMODULES external/freetype external/harfbuzz)
FetchContent_MakeAvailable(SDL3_ttf)

add_subdirectory(../core core)

find_package(nlohmann_json 3.10 CONFIG REQUIRED)
add_library(workbench_model playback.cpp cues.cpp session.cpp gates.cpp cable_motion.cpp)
target_link_libraries(workbench_model PUBLIC nnc_core PRIVATE nlohmann_json::nlohmann_json)
add_library(workbench_native audio.cpp audio_device.mm keyboard.cpp settings_view.mm library.mm editor.cpp board.cpp platform.mm composer.mm revision.cpp revision_view.mm)
target_sources(workbench_native PRIVATE intro.cpp stage_map.cpp tutorial.cpp feedback.cpp debugger.cpp tray.cpp capture.cpp clipboard.mm chip_engraving.mm cable_board_motion.cpp)
target_compile_options(workbench_native PRIVATE $<$<COMPILE_LANGUAGE:OBJCXX>:-fobjc-arc> -Wall -Wextra)
target_link_libraries(workbench_native PUBLIC workbench_model SDL3::SDL3-static
  "-framework CoreFoundation" "-framework AppKit" "-framework AVFAudio" "-framework QuartzCore" "-framework UniformTypeIdentifiers")
add_library(workbench_runtime STATIC input.cpp replay.mm draw_metal.mm timing.cpp)
target_link_libraries(workbench_runtime PUBLIC workbench_native SDL3_ttf::SDL3_ttf-static
  "-framework Metal" "-framework MetalPerformanceShaders")
target_compile_options(workbench_runtime PRIVATE $<$<COMPILE_LANGUAGE:OBJCXX>:-fobjc-arc> -Wall -Wextra)
add_executable(workbench workbench.cpp)
target_link_libraries(workbench PRIVATE workbench_runtime)
target_compile_options(workbench PRIVATE -Wall -Wextra)
set(gate_art icon.png add.svg sub.svg addc.svg mulc.svg pin-in.svg pin-out.svg chip.svg)
foreach(asset IN LISTS gate_art)
  configure_file(art/${asset} ${CMAKE_CURRENT_BINARY_DIR}/art/${asset} COPYONLY)
endforeach()
set(active 0)
configure_file(art/relu.svg.in ${CMAKE_CURRENT_BINARY_DIR}/art/relu.svg @ONLY)
set(active 1)
configure_file(art/relu.svg.in ${CMAKE_CURRENT_BINARY_DIR}/art/relu-on.svg @ONLY)

# SDL_GetBasePath() points to Contents/Resources in an application bundle.
# Keep the four animated i dots separate from the approved lettering.
set(trace_svg "${CMAKE_CURRENT_SOURCE_DIR}/../docs/design/brand/thinking-circuit/type/07.svg")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${trace_svg}")
file(READ "${trace_svg}" trace)
string(REGEX REPLACE "<circle [^>]*data-bit=\"[01]\"[^>]*/>" "" lettering "${trace}")
# A single ink mask serves the cover and the four-dot reveal on paper.
string(REPLACE "#262722" "#ffffff" lettering "${lettering}")
file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/art/trace.svg" CONTENT "${lettering}" @ONLY)
set(demo_art ${gate_art} relu.svg relu-on.svg trace.svg)
list(TRANSFORM demo_art PREPEND "${CMAKE_CURRENT_BINARY_DIR}/art/")
set_source_files_properties(${demo_art} PROPERTIES MACOSX_PACKAGE_LOCATION Resources/art)
file(GLOB music CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/music/*.flac")
list(LENGTH music track_count)
if(NOT track_count EQUAL 8)
  message(FATAL_ERROR "Expected the eight game tracks in app/music")
endif()
foreach(song IN LISTS music)
  get_filename_component(track "${song}" NAME)
  configure_file("${song}" "${CMAKE_CURRENT_BINARY_DIR}/music/${track}" COPYONLY)
endforeach()
set_source_files_properties(${music} PROPERTIES MACOSX_PACKAGE_LOCATION Resources/music)
add_executable(demo_bundle MACOSX_BUNDLE EXCLUDE_FROM_ALL workbench.cpp ${demo_art} ${music})
target_compile_definitions(demo_bundle PRIVATE TTC_DEMO)
target_compile_options(demo_bundle PRIVATE -Wall -Wextra)
target_link_libraries(demo_bundle PRIVATE workbench_runtime)
set_target_properties(demo_bundle PROPERTIES
  OUTPUT_NAME "The Thinking Circuit Demo"
  MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/DemoInfo.plist.in")
set(soundtrack "${CMAKE_CURRENT_SOURCE_DIR}/release/soundtrack.sha256")
add_custom_target(demo
  COMMAND ${CMAKE_COMMAND} -E chdir "$<TARGET_BUNDLE_DIR:demo_bundle>/Contents/Resources/music"
    /usr/bin/shasum -a 256 -c "${soundtrack}"
  COMMAND sh "${CMAKE_CURRENT_SOURCE_DIR}/scripts/package_demo.sh"
    "$<TARGET_BUNDLE_DIR:demo_bundle>" "${sdl3_SOURCE_DIR}" "${sdl3_ttf_SOURCE_DIR}"
  DEPENDS demo_bundle VERBATIM)

# 게이트 기하 테스트 (Metal 없이 돈다: gates.cpp는 그리기 인터페이스만 쓴다)
enable_testing()
find_package(Python3 REQUIRED COMPONENTS Interpreter)
add_test(NAME latency_summary_test
  COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/scripts/test_summarize_latency.py)
add_test(NAME release_prepare_test
  COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/release/test_prepare.py)
add_executable(gates_test gates_test.cpp)
target_include_directories(gates_test PRIVATE ../core)
target_link_libraries(gates_test PRIVATE workbench_model)
add_test(NAME gates_test COMMAND gates_test)

add_executable(editor_test editor_test.cpp)
target_link_libraries(editor_test PRIVATE workbench_native)
add_test(NAME editor_test COMMAND editor_test)

add_executable(audio_test audio_test.cpp)
target_link_libraries(audio_test PRIVATE workbench_native)
target_compile_options(audio_test PRIVATE -Wall -Wextra)
add_test(NAME soundtrack_test COMMAND /usr/bin/shasum -a 256 -c "${soundtrack}")
set_tests_properties(soundtrack_test PROPERTIES WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/music")
add_test(NAME audio_test COMMAND audio_test)
set_tests_properties(audio_test PROPERTIES TIMEOUT 20 ENVIRONMENT "SDL_VIDEO_DRIVER=no-video-allowed;SDL_AUDIO_DRIVER=disk")

add_executable(gate_art_test gate_art_test.mm)
target_compile_options(gate_art_test PRIVATE -fobjc-arc)
target_link_libraries(gate_art_test PRIVATE workbench_model "-framework AppKit" "-framework CoreGraphics")
add_test(NAME gate_art_test COMMAND gate_art_test)

add_executable(clipboard_test clipboard_test.mm input.cpp draw_metal.mm)
target_compile_options(clipboard_test PRIVATE $<$<COMPILE_LANGUAGE:OBJCXX>:-fobjc-arc> -Wall -Wextra)
target_link_libraries(clipboard_test PRIVATE workbench_native SDL3_ttf::SDL3_ttf-static
  "-framework Metal" "-framework MetalPerformanceShaders")
add_test(NAME clipboard_test COMMAND clipboard_test)
set_tests_properties(clipboard_test PROPERTIES TIMEOUT 30 ENVIRONMENT "SDL_VIDEO_DRIVER=no-video-allowed")
add_executable(settings_test settings_test.mm draw_metal.mm)
target_compile_options(settings_test PRIVATE -fobjc-arc -Wall -Wextra)
target_link_libraries(settings_test PRIVATE workbench_native SDL3_ttf::SDL3_ttf-static
  "-framework Metal" "-framework MetalPerformanceShaders")
add_test(NAME settings_test COMMAND settings_test)
set_tests_properties(settings_test PROPERTIES TIMEOUT 30 ENVIRONMENT "SDL_VIDEO_DRIVER=no-video-allowed")
add_executable(offscreen_test offscreen_test.mm)
target_compile_options(offscreen_test PRIVATE -fobjc-arc)
target_link_libraries(offscreen_test PRIVATE workbench_native)
add_dependencies(offscreen_test workbench)
add_test(NAME offscreen_test COMMAND offscreen_test $<TARGET_FILE:workbench>)
add_test(NAME keyboard_test COMMAND workbench --script keyboard)
add_test(NAME playback_test COMMAND workbench --script trace)
set_tests_properties(keyboard_test playback_test PROPERTIES TIMEOUT 30 ENVIRONMENT "SDL_VIDEO_DRIVER=no-video-allowed")
set_tests_properties(offscreen_test PROPERTIES TIMEOUT 30)
add_executable(composer_test composer_test.mm)
target_compile_options(composer_test PRIVATE -fobjc-arc -Wall -Wextra)
target_link_libraries(composer_test PRIVATE workbench_native)
add_dependencies(composer_test workbench)
add_test(NAME composer_test COMMAND composer_test)
set_tests_properties(gates_test editor_test gate_art_test offscreen_test composer_test PROPERTIES
  ENVIRONMENT "SDL_VIDEO_DRIVER=no-video-allowed")

add_executable(capture_test capture_test.mm input.cpp draw_metal.mm)
target_compile_options(capture_test PRIVATE $<$<COMPILE_LANGUAGE:OBJCXX>:-fobjc-arc> -Wall -Wextra)
target_link_libraries(capture_test PRIVATE workbench_native SDL3_ttf::SDL3_ttf-static
  "-framework Metal" "-framework MetalPerformanceShaders")
add_test(NAME capture_test COMMAND capture_test)
set_tests_properties(capture_test PROPERTIES ENVIRONMENT "SDL_VIDEO_DRIVER=no-video-allowed" TIMEOUT 30)

if(CMAKE_CONFIGURATION_TYPES)
  foreach(target workbench gate_art_test)
    add_custom_command(TARGET ${target} POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_directory
      ${CMAKE_CURRENT_BINARY_DIR}/art $<TARGET_FILE_DIR:${target}>/art)
  endforeach()
  foreach(target workbench audio_test)
    add_custom_command(TARGET ${target} POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_directory
      ${CMAKE_CURRENT_BINARY_DIR}/music $<TARGET_FILE_DIR:${target}>/music)
  endforeach()
endif()

add_executable(campaign_test campaign_test.mm input.cpp draw_metal.mm)
target_compile_options(campaign_test PRIVATE $<$<COMPILE_LANGUAGE:OBJCXX>:-fobjc-arc> -Wall -Wextra)
target_link_libraries(campaign_test PRIVATE workbench_native SDL3_ttf::SDL3_ttf-static "-framework Metal" "-framework MetalPerformanceShaders")
add_test(NAME campaign_test COMMAND campaign_test)
set_tests_properties(campaign_test PROPERTIES ENVIRONMENT "SDL_VIDEO_DRIVER=no-video-allowed" TIMEOUT 30)

add_executable(library_test library_test.mm input.cpp draw_metal.mm)
target_compile_options(library_test PRIVATE $<$<COMPILE_LANGUAGE:OBJCXX>:-fobjc-arc> -Wall -Wextra)
target_link_libraries(library_test PRIVATE workbench_native SDL3_ttf::SDL3_ttf-static "-framework Metal" "-framework MetalPerformanceShaders")
add_test(NAME library_test COMMAND library_test)
set_tests_properties(library_test PROPERTIES ENVIRONMENT "SDL_VIDEO_DRIVER=no-video-allowed" TIMEOUT 30)

add_executable(gesture_test gesture_test.mm input.cpp draw_metal.mm)
target_compile_options(gesture_test PRIVATE $<$<COMPILE_LANGUAGE:OBJCXX>:-fobjc-arc> -Wall -Wextra)
target_link_libraries(gesture_test PRIVATE workbench_native SDL3_ttf::SDL3_ttf-static "-framework Metal" "-framework MetalPerformanceShaders")
add_test(NAME gesture_test COMMAND gesture_test)
set_tests_properties(gesture_test PROPERTIES ENVIRONMENT "SDL_VIDEO_DRIVER=no-video-allowed" TIMEOUT 30)

add_executable(timing_test timing_test.cpp timing.cpp input.cpp)
target_compile_options(timing_test PRIVATE -Wall -Wextra)
target_link_libraries(timing_test PRIVATE workbench_native)
add_test(NAME timing_test COMMAND timing_test)
set_tests_properties(timing_test PROPERTIES ENVIRONMENT "SDL_VIDEO_DRIVER=no-video-allowed" TIMEOUT 10)

# Real AppKit responders in an unordered window; no desktop input or activation.
add_executable(focus_test focus_test.mm input.cpp)
target_compile_options(focus_test PRIVATE $<$<COMPILE_LANGUAGE:OBJCXX>:-fobjc-arc> -Wall -Wextra)
target_link_libraries(focus_test PRIVATE workbench_native)
add_test(NAME focus_test COMMAND focus_test)
set_tests_properties(focus_test PROPERTIES ENVIRONMENT "SDL_VIDEO_DRIVER=no-video-allowed" TIMEOUT 30)

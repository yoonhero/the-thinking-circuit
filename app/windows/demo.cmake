# Static MinGW build. Pin the font files independently of the fonts installed on the player's PC.
function(game_font path name digest)
  file(DOWNLOAD
    "https://raw.githubusercontent.com/google/fonts/214da10a99e5a6d390cb7465c4bd217f4d3f41ce/ofl/${path}"
    "${CMAKE_CURRENT_BINARY_DIR}/art/${name}" TLS_VERIFY ON EXPECTED_HASH "SHA256=${digest}")
endfunction()
game_font("notosanskr/NotoSansKR%5Bwght%5D.ttf" Korean.ttf 194018e6b2b293a7964f037b25c0249ce1418bc9ab3c971060a03aa57861e252)
game_font("notosanskr/OFL.txt" Korean-OFL.txt 1c05c68c34f9708415aada51f17e1b0092d2cea709bf4a94cd38114f9e73d7d9)
game_font("jetbrainsmono/JetBrainsMono%5Bwght%5D.ttf" Mono.ttf 48715a42ec242c21e9f02692891e147d022299a52e48d5e413e1a942193ffeda)
game_font("jetbrainsmono/OFL.txt" Mono-OFL.txt b2fe5e8987594e9ffd1d2ca52a2f5d73eb8335243893c5d6254b5ad69269591d)
list(APPEND demo_art "${CMAKE_CURRENT_BINARY_DIR}/art/Korean.ttf" "${CMAKE_CURRENT_BINARY_DIR}/art/Mono.ttf"
  "${CMAKE_CURRENT_BINARY_DIR}/art/Korean-OFL.txt" "${CMAKE_CURRENT_BINARY_DIR}/art/Mono-OFL.txt")

set(notices "${CMAKE_CURRENT_BINARY_DIR}/ThirdPartyNotices.txt")
file(WRITE "${notices}" "The Thinking Circuit Demo\n")
function(notice title path)
  file(READ "${path}" terms)
  file(APPEND "${notices}" "\n${title}\n${terms}\n")
endfunction()
notice(SDL "${sdl3_SOURCE_DIR}/LICENSE.txt")
notice(SDL_ttf "${sdl3_ttf_SOURCE_DIR}/LICENSE.txt")
notice(HarfBuzz "${sdl3_ttf_SOURCE_DIR}/external/harfbuzz/COPYING")
notice("Portions of this software are copyright © 2023 The FreeType Project (www.freetype.org). All rights reserved."
  "${sdl3_ttf_SOURCE_DIR}/external/freetype/docs/FTL.TXT")
notice(nlohmann/json licenses/nlohmann-json.txt)
notice(LunaSVG "${lunasvg_SOURCE_DIR}/LICENSE")
notice(PlutoVG "${lunasvg_SOURCE_DIR}/plutovg/LICENSE")
notice(utf8proc "${utf8proc_SOURCE_DIR}/LICENSE.md")
notice(MinGW-w64 licenses/mingw-w64.txt)
notice(winpthreads licenses/winpthreads.txt)

# Use the release metadata of the shared demo instead of maintaining two version numbers.
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/DemoInfo.plist.in")
file(READ DemoInfo.plist.in plist)
string(REGEX MATCH "<key>CFBundleShortVersionString</key>[ \n]*<string>([0-9]+[.][0-9]+[.][0-9]+)</string>" match "${plist}")
set(demo_version "${CMAKE_MATCH_1}")
string(REPLACE "." "," demo_version_numbers "${demo_version}")
string(REGEX MATCH "<key>CFBundleVersion</key>[ \n]*<string>([0-9]+)</string>" match "${plist}")
set(demo_build "${CMAKE_MATCH_1}")
if(NOT demo_version OR NOT demo_build)
  message(FATAL_ERROR "Missing demo release version in DemoInfo.plist.in")
endif()
enable_language(RC)
configure_file(windows/demo.rc.in demo.rc @ONLY)
configure_file(windows/demo.manifest.in demo.manifest @ONLY)
set_source_files_properties("${CMAKE_CURRENT_BINARY_DIR}/demo.rc" PROPERTIES
  OBJECT_DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/demo.manifest;${CMAKE_CURRENT_SOURCE_DIR}/windows/icon.ico")
add_executable(demo_bundle WIN32 workbench.cpp "${CMAKE_CURRENT_BINARY_DIR}/demo.rc")
target_include_directories(demo_bundle PRIVATE "${CMAKE_CURRENT_BINARY_DIR}" windows)
target_compile_definitions(demo_bundle PRIVATE TTC_DEMO)
target_link_libraries(demo_bundle PRIVATE workbench_runtime)
target_link_options(demo_bundle PRIVATE -s)
set_target_properties(demo_bundle PROPERTIES OUTPUT_NAME "The Thinking Circuit Demo")
find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(package_check)
if(NOT CMAKE_CROSSCOMPILING OR CMAKE_CROSSCOMPILING_EMULATOR)
  set(package_check --check --runner ${CMAKE_CROSSCOMPILING_EMULATOR})
endif()
add_custom_target(demo
  COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/windows/package.py"
    "The-Thinking-Circuit-Windows-x64.zip" "$<TARGET_FILE:demo_bundle>"
    "${notices}" "${CMAKE_CURRENT_SOURCE_DIR}/windows/Play.txt" ${demo_art} ${package_check}
  WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
  DEPENDS demo_bundle VERBATIM)

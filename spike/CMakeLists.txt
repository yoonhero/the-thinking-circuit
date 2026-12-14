# 작업 0 스파이크 (버리는 코드). plans/first-playable.md §2 작업 0, §6 기록표.
cmake_minimum_required(VERSION 3.24)
project(nnc_spike LANGUAGES C CXX OBJCXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_DEPLOYMENT_TARGET 13.0)

include(FetchContent)
set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
FetchContent_Declare(SDL3
  GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
  GIT_TAG release-3.4.20
  GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(SDL3)

set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
set(SDLTTF_VENDORED ON CACHE BOOL "" FORCE)
set(SDLTTF_HARFBUZZ ON CACHE BOOL "" FORCE)
set(SDLTTF_PLUTOSVG OFF CACHE BOOL "" FORCE)
set(SDLTTF_SAMPLES OFF CACHE BOOL "" FORCE)
FetchContent_Declare(SDL3_ttf
  GIT_REPOSITORY https://github.com/libsdl-org/SDL_ttf.git
  GIT_TAG release-3.2.2
  GIT_SHALLOW TRUE
  GIT_SUBMODULES external/freetype external/harfbuzz)
FetchContent_MakeAvailable(SDL3_ttf)

# 1) Metal 프레임 표시 시각과 입력→화면 지연
add_executable(present_latency present_latency.mm)
target_link_libraries(present_latency PRIVATE SDL3::SDL3-static "-framework Metal" "-framework QuartzCore" "-framework AppKit")
target_compile_options(present_latency PRIVATE -fobjc-arc)

# 2) 한글 회로 이름 입력 (조합 표시, 받침 수정, 확정, 저장 후 복원)
add_executable(ime_name ime_name.cpp)
target_link_libraries(ime_name PRIVATE SDL3::SDL3-static SDL3_ttf::SDL3_ttf-static)

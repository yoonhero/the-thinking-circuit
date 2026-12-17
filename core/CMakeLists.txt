# 순수 C++ 코어: 창 없이 빌드·테스트한다. plans/first-playable.md 작업 1~2.
cmake_minimum_required(VERSION 3.24)
project(nnc_core LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(nnc_core graph.cpp judge.cpp)
target_include_directories(nnc_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_options(nnc_core PRIVATE -Wall -Wextra -Wpedantic -Werror)

enable_testing()
foreach(test graph_test judge_test)
  add_executable(${test} ${test}.cpp)
  target_link_libraries(${test} PRIVATE nnc_core)
  target_compile_options(${test} PRIVATE -Wall -Wextra -Werror)
  # MinGW-w64 does not ship libubsan. Keep the instrumentation on macOS and Linux.
  if(NOT WIN32)
    target_compile_options(${test} PRIVATE -fsanitize=undefined)
    target_link_options(${test} PRIVATE -fsanitize=undefined)
  endif()
  add_test(NAME ${test} COMMAND ${test})
endforeach()

# 벤치마크: Release로 빌드해 직접 실행한다 (ctest에 넣지 않음)
add_executable(judge_bench judge_bench.cpp)
target_link_libraries(judge_bench PRIVATE nnc_core)

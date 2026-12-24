# 순수 C++ 코어: 창 없이 빌드·테스트한다. plans/first-playable.md 작업 1~2.
cmake_minimum_required(VERSION 3.24)
project(nnc_core LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(nnc_core graph.cpp judge.cpp batch.cpp)
set_source_files_properties(batch.cpp PROPERTIES COMPILE_OPTIONS "-fno-fast-math;-ffp-contract=off")
target_include_directories(nnc_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_options(nnc_core PRIVATE -Wall -Wextra -Wpedantic -Werror)

enable_testing()
add_executable(graph_test graph_test.cpp)
target_link_libraries(graph_test PRIVATE nnc_core)
target_compile_options(graph_test PRIVATE -Wall -Wextra -Werror -fsanitize=undefined)  # ASan은 이 Mac(macOS 27.2)에서 dyld 초기화 중 멈춰 뺐다
target_link_options(graph_test PRIVATE -fsanitize=undefined)
add_test(NAME graph_test COMMAND graph_test)

add_executable(judge_test judge_test.cpp)
target_link_libraries(judge_test PRIVATE nnc_core)
target_compile_options(judge_test PRIVATE -Wall -Wextra -Werror -fsanitize=undefined)
target_link_options(judge_test PRIVATE -fsanitize=undefined)
add_test(NAME judge_test COMMAND judge_test)

# 벤치마크: Release로 빌드해 직접 실행한다 (ctest에 넣지 않음)
add_executable(judge_bench judge_bench.cpp)
target_link_libraries(judge_bench PRIVATE nnc_core)

add_executable(batch_test batch_test.cpp)
target_link_libraries(batch_test PRIVATE nnc_core)
add_test(NAME batch_test COMMAND batch_test)

cmake_minimum_required(VERSION 3.20)
project(WinChessNativeTests LANGUAGES CXX)

option(WINCHESS_BUILD_BENCHMARKS "Build the fixed-depth native benchmark" OFF)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Threads REQUIRED)

enable_testing()

add_executable(winchess_core_tests ChessTests/ChessCoreTests.cpp)
target_include_directories(winchess_core_tests PRIVATE ChessDLL)
target_link_libraries(winchess_core_tests PRIVATE Threads::Threads)

if(MSVC)
  target_compile_options(winchess_core_tests PRIVATE /W4 /permissive-)
else()
  target_compile_options(winchess_core_tests PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_test(NAME winchess_core_regressions COMMAND winchess_core_tests)

if(WINCHESS_BUILD_BENCHMARKS)
  add_executable(winchess_search_benchmarks ChessTests/ChessSearchBenchmarks.cpp)
  target_include_directories(winchess_search_benchmarks PRIVATE ChessDLL)
  target_link_libraries(winchess_search_benchmarks PRIVATE Threads::Threads)
  if(MSVC)
    target_compile_options(winchess_search_benchmarks PRIVATE /W4 /permissive-)
  else()
    target_compile_options(winchess_search_benchmarks PRIVATE -Wall -Wextra -Wpedantic)
  endif()
endif()

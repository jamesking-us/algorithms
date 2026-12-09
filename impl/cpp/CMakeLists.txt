cmake_minimum_required(VERSION 3.20)
project(algoviz CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT MSVC)
  add_compile_options(-Wall -Wextra -Wpedantic -ffp-contract=off)
endif()

# Every .cpp under topics/ registers itself, so adding a topic means adding one file.
file(GLOB_RECURSE TOPIC_SOURCES CONFIGURE_DEPENDS topics/*.cpp)

add_executable(algoviz-runner runner.cpp ${TOPIC_SOURCES})
target_include_directories(algoviz-runner PRIVATE include)

enable_testing()
add_executable(algoviz-tests tests/tracer_tests.cpp)
target_include_directories(algoviz-tests PRIVATE include)
target_compile_definitions(algoviz-tests PRIVATE SPEC_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../../spec")
add_test(NAME tracer COMMAND algoviz-tests)

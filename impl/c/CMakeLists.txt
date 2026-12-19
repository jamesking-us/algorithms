cmake_minimum_required(VERSION 3.20)
project(algoviz_c C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()
# -ffp-contract=off: never fuse a multiply and an add, so reals agree with the other languages bit for bit.
add_compile_options(-Wall -Wextra -Wpedantic -Werror -ffp-contract=off)

add_library(algoviz STATIC src/memory.c src/json.c src/prng.c src/fmath.c src/tracer.c)
target_include_directories(algoviz PUBLIC include)
target_link_libraries(algoviz PUBLIC m)

# Every .c under topics/ is a topic. Adding one means adding a file: CMake finds it, gives it its own
# ALGOVIZ_TOPIC_SYMBOL (algoviz_topic_<module>__<topic>) and lists it in the generated registry.c.
file(GLOB_RECURSE TOPIC_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/topics/*.c)
list(SORT TOPIC_SOURCES)
set(TOPIC_DECLARATIONS "")
set(TOPIC_ENTRIES "")
foreach(source IN LISTS TOPIC_SOURCES)
  file(RELATIVE_PATH relative ${CMAKE_CURRENT_SOURCE_DIR}/topics ${source})
  string(REGEX REPLACE "\\.c$" "" stem "${relative}")
  string(REPLACE "/" "__" stem "${stem}")
  string(MAKE_C_IDENTIFIER "algoviz_topic_${stem}" symbol)
  set_source_files_properties(${source} PROPERTIES COMPILE_DEFINITIONS "ALGOVIZ_TOPIC_SYMBOL=${symbol}")
  string(APPEND TOPIC_DECLARATIONS "extern const AvTopic ${symbol};\n")
  string(APPEND TOPIC_ENTRIES "  &${symbol},\n")
endforeach()
configure_file(registry.c.in ${CMAKE_CURRENT_BINARY_DIR}/registry.c @ONLY)

add_executable(algoviz-runner runner.c ${CMAKE_CURRENT_BINARY_DIR}/registry.c ${TOPIC_SOURCES})
target_link_libraries(algoviz-runner PRIVATE algoviz)

enable_testing()
add_executable(algoviz-tests tests/tracer_tests.c)
target_link_libraries(algoviz-tests PRIVATE algoviz)
target_compile_definitions(algoviz-tests PRIVATE SPEC_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../../spec")
add_test(NAME tracer COMMAND algoviz-tests)

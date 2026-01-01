cmake_minimum_required(VERSION 3.24)
project(redline LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(REDLINE_SANITIZE "Build with address and undefined behaviour sanitizers" OFF)

add_library(core STATIC src/tree.cpp src/parse.cpp src/judge.cpp src/sheet.cpp)
target_include_directories(core PUBLIC src)
target_compile_options(core PUBLIC -Wall -Wextra -Wpedantic -ffp-contract=off)

if(EMSCRIPTEN)
  target_compile_options(core PUBLIC -fwasm-exceptions)
  target_link_options(core PUBLIC -fwasm-exceptions -sSTACK_SIZE=1048576 -sALLOW_MEMORY_GROWTH=1)
endif()

if(REDLINE_SANITIZE)
  target_compile_options(core PUBLIC -fsanitize=address,undefined -fno-omit-frame-pointer)
  target_link_options(core PUBLIC -fsanitize=address,undefined)
endif()

add_executable(spec spec/spec.cpp)
target_link_libraries(spec PRIVATE core)
enable_testing()
add_test(NAME spec COMMAND spec)

if(EMSCRIPTEN)
  add_executable(redline src/web.cpp)
  target_link_libraries(redline PRIVATE core)
  target_link_options(redline PRIVATE
    -sSINGLE_FILE=1
    -sMODULARIZE=1
    -sEXPORT_NAME=Redline
    -sENVIRONMENT=web,node
    -sEXPORTED_FUNCTIONS=_check
    -sEXPORTED_RUNTIME_METHODS=ccall)
  set_target_properties(redline PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_SOURCE_DIR}/page)
  set_target_properties(spec PROPERTIES SUFFIX .js)
else()
  add_executable(trials trials/trials.cpp)
  target_link_libraries(trials PRIVATE core)
  find_package(Python3 COMPONENTS Interpreter)
  if(Python3_FOUND)
    add_custom_target(bench
      COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/trials/fetch.py
      COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/trials/make_pairs.py
      COMMAND $<TARGET_FILE:trials> pairs ${CMAKE_SOURCE_DIR}/trials/cache/pairs.tsv train-medium
      COMMAND $<TARGET_FILE:trials> slip
      DEPENDS trials
      USES_TERMINAL)
  endif()
endif()
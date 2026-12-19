# Unbounded rules core.
#   cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug && cmake --build build && ctest --test-dir build
# Debug builds turn on AddressSanitizer and UndefinedBehaviorSanitizer (GCC/Clang).
#
# Targets:
#   unbounded_core   standard C++20 rules engine. No JSON, no I/O, no globals, no floating point.
#   unbounded_io     the JSON boundary (load fights/kits/rules, write reports). Depends on nlohmann/json.
#   fight-validate   the CLI (same flags, output and exit codes as the TypeScript one).
#   unbounded_tests  Catch2 tests, ported from the TypeScript suite.

cmake_minimum_required(VERSION 3.20)
project(unbounded LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()

option(UNBOUNDED_SANITIZE "ASan + UBSan in Debug builds" ON)

# Warnings as errors on our own code (not on the vendored headers).
function(unbounded_warnings target)
  if(MSVC)
    target_compile_options(${target} PRIVATE /W4 /WX /permissive- /utf-8)
  else()
    target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wsign-conversion -Werror)
  endif()
endfunction()

function(unbounded_sanitize target)
  if(UNBOUNDED_SANITIZE AND CMAKE_BUILD_TYPE STREQUAL "Debug" AND NOT MSVC AND NOT EMSCRIPTEN)
    target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all)
    target_link_options(${target} PRIVATE -fsanitize=address,undefined)
  endif()
endfunction()

# ---------- core ----------
add_library(unbounded_core core/src/validator.cpp core/src/movement.cpp core/src/space.cpp)
target_include_directories(unbounded_core PUBLIC core/include)
unbounded_warnings(unbounded_core)
unbounded_sanitize(unbounded_core)

# ---------- io ----------
add_library(nlohmann_json INTERFACE)
target_include_directories(nlohmann_json SYSTEM INTERFACE third_party)

add_library(unbounded_io io/src/load.cpp io/src/report_json.cpp io/src/report_text.cpp io/src/report_md.cpp)
target_include_directories(unbounded_io PUBLIC io/include)
target_link_libraries(unbounded_io PUBLIC unbounded_core nlohmann_json)
unbounded_warnings(unbounded_io)
unbounded_sanitize(unbounded_io)

# ---------- cli ----------
add_executable(fight-validate cli/main.cpp)
target_link_libraries(fight-validate PRIVATE unbounded_io)
unbounded_warnings(fight-validate)
unbounded_sanitize(fight-validate)

add_executable(movement-report cli/movement_report.cpp)
target_link_libraries(movement-report PRIVATE unbounded_io)
unbounded_warnings(movement-report)
unbounded_sanitize(movement-report)

# ---------- tests ----------
include(CTest)
if(BUILD_TESTING)
  add_library(catch2_main STATIC tests/catch_main.cpp)
  target_include_directories(catch2_main SYSTEM PUBLIC third_party)
  unbounded_sanitize(catch2_main)

  add_executable(unbounded_tests tests/helpers.cpp tests/error_classes_test.cpp tests/mobs_and_states_test.cpp tests/real_fight_test.cpp tests/core_test.cpp tests/space_test.cpp)
  target_link_libraries(unbounded_tests PRIVATE unbounded_io catch2_main)
  target_compile_definitions(unbounded_tests PRIVATE UNBOUNDED_ROOT="${CMAKE_CURRENT_SOURCE_DIR}")
  unbounded_warnings(unbounded_tests)
  unbounded_sanitize(unbounded_tests)
  add_test(NAME unit COMMAND unbounded_tests)

  # Golden reports, pinned by hash. Phase 1: the TypeScript validator's output. Updated 2026-12-19
  # (space step): the wall-splat range gate now computes instead of warning. Updated again
  # 2026-12-19 (rules and estimates): Zeus vs. Wraiths passes; estimates and new rules applied.
  foreach(golden
      "zeus-vs-bia:0:e9de0293f331262e8d238dd06dff54f114a90c43ae32354c179b803a8f086dbb"
      "zeus-vs-kronus:1:0f383e7a86b200ead118bda89ba7b56dc13ca68c74d1a1574dc8ba77dc25802f"
      "zeus-vs-wraiths:0:6c83fa5b205ffcec1721326c9d4e42eca677381e68000a15193d473a550e8f15")
    string(REPLACE ":" ";" golden "${golden}")
    list(GET golden 0 name)
    list(GET golden 1 rc)
    list(GET golden 2 sha)
    add_test(NAME golden_${name} COMMAND ${CMAKE_COMMAND}
      -DEXE=$<TARGET_FILE:fight-validate> -DFIGHT=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/fights/${name}.json
      -DOUT=${CMAKE_CURRENT_BINARY_DIR}/golden-${name}.json -DSHA=${sha} -DRC=${rc}
      -P ${CMAKE_CURRENT_SOURCE_DIR}/tools/check_golden.cmake)
  endforeach()

  # The core must stay free of floating point (determinism across CPUs).
  add_test(NAME core_has_no_floats COMMAND ${CMAKE_COMMAND} -DDIR=${CMAKE_CURRENT_SOURCE_DIR}/core -P ${CMAKE_CURRENT_SOURCE_DIR}/tools/check_no_floats.cmake)
endif()

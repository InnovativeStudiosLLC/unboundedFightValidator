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
add_library(unbounded_core core/src/validator.cpp core/src/movement.cpp core/src/space.cpp core/src/ai.cpp core/src/batch.cpp)
target_include_directories(unbounded_core PUBLIC core/include)
unbounded_warnings(unbounded_core)
unbounded_sanitize(unbounded_core)

# ---------- io ----------
add_library(nlohmann_json INTERFACE)
target_include_directories(nlohmann_json SYSTEM INTERFACE third_party)

add_library(unbounded_io io/src/load.cpp io/src/report_json.cpp io/src/report_text.cpp io/src/report_md.cpp io/src/match.cpp io/src/mes.cpp)
target_include_directories(unbounded_io PUBLIC io/include)
target_link_libraries(unbounded_io PUBLIC unbounded_core nlohmann_json)
unbounded_warnings(unbounded_io)
unbounded_sanitize(unbounded_io)

# ---------- cli ----------
add_executable(fight-validate cli/main.cpp)
target_link_libraries(fight-validate PRIVATE unbounded_io)
unbounded_warnings(fight-validate)
unbounded_sanitize(fight-validate)

add_executable(fight-sim cli/main.cpp)
target_link_libraries(fight-sim PRIVATE unbounded_io)
target_compile_definitions(fight-sim PRIVATE UB_SIM_DEFAULT)
unbounded_warnings(fight-sim)
unbounded_sanitize(fight-sim)

add_executable(fight-play cli/play.cpp)
target_link_libraries(fight-play PRIVATE unbounded_io)
unbounded_warnings(fight-play)
unbounded_sanitize(fight-play)

# Phase 4: many seeds, ledger off, threads. Build it Release for real runs.
find_package(Threads REQUIRED)
add_executable(fight-batch cli/batch.cpp)
target_link_libraries(fight-batch PRIVATE unbounded_io Threads::Threads)
unbounded_warnings(fight-batch)
unbounded_sanitize(fight-batch)

add_executable(fight-archetypes cli/archetypes.cpp)
target_link_libraries(fight-archetypes PRIVATE unbounded_io Threads::Threads)
unbounded_warnings(fight-archetypes)
unbounded_sanitize(fight-archetypes)

add_executable(fight-mes cli/mes.cpp)
target_link_libraries(fight-mes PRIVATE unbounded_io)
unbounded_warnings(fight-mes)
unbounded_sanitize(fight-mes)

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

  add_executable(unbounded_tests tests/helpers.cpp tests/error_classes_test.cpp tests/mobs_and_states_test.cpp tests/real_fight_test.cpp tests/core_test.cpp tests/space_test.cpp tests/run_forward_test.cpp tests/multi_fighter_test.cpp tests/play_test.cpp tests/batch_test.cpp tests/archetype_test.cpp tests/parry_test.cpp tests/hermes_test.cpp tests/mes_test.cpp tests/seasons_test.cpp)
  target_link_libraries(unbounded_tests PRIVATE unbounded_io catch2_main)
  target_compile_definitions(unbounded_tests PRIVATE UNBOUNDED_ROOT="${CMAKE_CURRENT_SOURCE_DIR}")
  unbounded_warnings(unbounded_tests)
  unbounded_sanitize(unbounded_tests)
  add_test(NAME unit COMMAND unbounded_tests)

  # Golden reports, pinned by hash. Phase 1: the TypeScript validator's output. Updated 2026-12-19
  # (space step): the wall-splat range gate now computes instead of warning. Updated again
  # 2026-12-19 (rules and estimates): Zeus vs. Wraiths passes; estimates and new rules applied.
  # 2026-12-19 (choreography): Zeus vs. Kronus rebuilt from the sim and checked on the clock (4th field
  # = extra flags); gods respawn with a full reset, so Zeus ends the Wraiths fight bodiless, not KO'd.
  # Crown fight added (pinned untimed, as approved). Parried attacks cost 4%; rest and regen pay only on
  # neutral beats (both Jacob, 2026-12-19). Zeus vs. Zelus added (Μίμησις); damage rounds down.
  # 2026-12-20 (Phase 3, Jacob): moving no longer wipes advantage; it shrinks by the frames the movement
  # takes. Only the adv column changed from the pinned reports; every fight still passes.
  # 2026-12-28: Zeus, Leonidas & Aspasia vs. Demeter added, approved by Jacob (pinned on the clock: her seeds and pin are timed).
  foreach(golden
      "zeus-vs-bia:0:45357cfc798887a80c166463c63fe7267cf136510efce9ac579a354ccae81985"
      "zeus-vs-kronus:0:bb4229c8d9dc7864f43cef1b0018b3597495ddd4827fba90edb85bcf98e61521:--clock"
      "zeus-vs-leonidas:0:df737e1cfb418b2719057d9e85f0383e096637a939ce89be8407638935ffb008"
      "zeus-vs-wraiths:0:22eb3156f30d59f1c3a630e2e5379195b164d3901d3f848e1b38bb312ec9c550"
      "zeus-vs-zelus:0:9b454eb58577745a6196400860332fc8f3808b3068a64faa1da7d071672e2221"
      "zeus-leonidas-aspasia-vs-demeter:0:747f7b1047b2677d9acaaed1fdd5f32b665a39cc5db88e154ec68a082b1ea2d8:--clock")
    string(REPLACE ":" ";" golden "${golden}")
    list(GET golden 0 name)
    list(GET golden 1 rc)
    list(GET golden 2 sha)
    set(flags "")
    list(LENGTH golden n)
    if(n GREATER 3)
      list(GET golden 3 flags)
    endif()
    add_test(NAME golden_${name} COMMAND ${CMAKE_COMMAND}
      -DEXE=$<TARGET_FILE:fight-validate> -DFIGHT=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/fights/${name}.json
      -DOUT=${CMAKE_CURRENT_BINARY_DIR}/golden-${name}.json -DSHA=${sha} -DRC=${rc} -DFLAGS=${flags}
      -P ${CMAKE_CURRENT_SOURCE_DIR}/tools/check_golden.cmake)
  endforeach()

  # Phase 2 (2026-12-19): the simulator's output (claims ignored, clock on), pinned the same way.
  foreach(golden
      "zeus-vs-bia:0:8565f64ef16f42739652f2d425bae527bb59d2a1d7146213e70a38c94183a649"
      "zeus-vs-wraiths:0:6befe1037aefbc4b113b21be8bb963d391e0249502f6e176be8391dde5ee3d9f"
      "zeus-vs-kronus:0:bb4229c8d9dc7864f43cef1b0018b3597495ddd4827fba90edb85bcf98e61521"
      "zeus-vs-leonidas:0:bd2a530d411c8ae5100c2dc4d0509869ad565127700cd1d80fcc220b173aeb87"
      "zeus-vs-zelus:0:cad3d6115edff90c2ef1dfaac1e3f86464703fe3dec903bc7242a82c427c992e"
      "zeus-leonidas-aspasia-vs-demeter:0:747f7b1047b2677d9acaaed1fdd5f32b665a39cc5db88e154ec68a082b1ea2d8")
    string(REPLACE ":" ";" golden "${golden}")
    list(GET golden 0 name)
    list(GET golden 1 rc)
    list(GET golden 2 sha)
    add_test(NAME sim_golden_${name} COMMAND ${CMAKE_COMMAND}
      -DEXE=$<TARGET_FILE:fight-sim> -DFIGHT=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/fights/${name}.json
      -DOUT=${CMAKE_CURRENT_BINARY_DIR}/sim-golden-${name}.json -DSHA=${sha} -DRC=${rc}
      -P ${CMAKE_CURRENT_SOURCE_DIR}/tools/check_golden.cmake)
  endforeach()

  # Phase 4 (2026-12-21): balance totals for 200 seeds of the Phase 3 matchup, pinned the same way.
  # Pinned from a Release build; Debug must match it (the core is integer-only). Zeus wins 154/200.
  # 2026-12-21: re-pinned (with zeus-vs-bia above) after Bia's movement ratings (Jacob). #33 is out of range by 27f, not 26f.
  add_test(NAME batch_golden_zeus-vs-bia COMMAND ${CMAKE_COMMAND}
    -DEXE=$<TARGET_FILE:fight-batch> -DROOT=${CMAKE_CURRENT_SOURCE_DIR} -DA=zeus:1 -DB=bia:2 -DSEEDS=200
    -DOUT=${CMAKE_CURRENT_BINARY_DIR}/batch-golden-zeus-vs-bia.json -DSHA=73c07e962108a6a844c2eef360254794f609835ad4f726ba6cc4d44cc9cfcd57
    -P ${CMAKE_CURRENT_SOURCE_DIR}/tools/check_batch_golden.cmake)

  # The core must stay free of floating point (determinism across CPUs).
  add_test(NAME core_has_no_floats COMMAND ${CMAKE_COMMAND} -DDIR=${CMAKE_CURRENT_SOURCE_DIR}/core -P ${CMAKE_CURRENT_SOURCE_DIR}/tools/check_no_floats.cmake)
endif()

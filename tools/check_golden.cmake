# Golden-output check: runs fight-validate --json on one fight and compares the exit code and the
# SHA-256 of the report with the values pinned in CMakeLists.txt. The pinned hashes are the
# TypeScript validator's output at the Phase 1 parity point (2026-12-19), so this keeps the C++ engine
# byte-identical to it. If a deliberate change alters a report, inspect the diff and update the hash.
#   -DEXE=<fight-validate> -DFIGHT=<fight.json> -DSHA=<sha256> -DRC=<exit code> [-DFLAGS=--clock]
execute_process(COMMAND "${EXE}" "${FIGHT}" --json ${FLAGS} OUTPUT_FILE "${OUT}" RESULT_VARIABLE rc)
file(SHA256 "${OUT}" sha)
if(NOT rc EQUAL RC)
  message(FATAL_ERROR "${FIGHT}: exit ${rc}, expected ${RC}")
endif()
if(NOT sha STREQUAL SHA)
  message(FATAL_ERROR "${FIGHT}: report changed.\n  got      ${sha}\n  expected ${SHA}\n  report:  ${OUT}")
endif()

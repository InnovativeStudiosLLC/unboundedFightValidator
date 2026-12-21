# Balance golden: runs fight-batch --json on one matchup and compares the SHA-256 of the totals with
# the value pinned in CMakeLists.txt. Any rules, kit, profile or AI change that moves a balance number
# changes the hash: inspect the totals and update it.
#   -DEXE=<fight-batch> -DROOT=<repo> -DA=zeus:1 -DB=bia:2 -DSEEDS=<n> -DOUT=<file> -DSHA=<sha256>
execute_process(COMMAND "${EXE}" --matchup ${A} ${B} --seeds ${SEEDS} --threads 2 --json --root "${ROOT}" OUTPUT_FILE "${OUT}" RESULT_VARIABLE rc)
file(SHA256 "${OUT}" sha)
if(NOT rc EQUAL 0)
  message(FATAL_ERROR "${A} vs. ${B}: exit ${rc}, expected 0 (illegal or stalled AI fights?)\n  totals: ${OUT}")
endif()
if(NOT sha STREQUAL SHA)
  message(FATAL_ERROR "${A} vs. ${B}: balance totals changed.\n  got      ${sha}\n  expected ${SHA}\n  totals:  ${OUT}")
endif()

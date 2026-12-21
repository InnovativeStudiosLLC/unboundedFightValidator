#pragma once
// The batch commands, shared by their own executables and by `fight-validate batch|archetypes`,
// which saves what they print. `out` gets the results, `timing` the lines that change run to run.
// Returns the exit code: 0 = done, 1 = illegal AI step or stalled fight, 2 = bad input.

#include <ostream>
#include <string>
#include <vector>

int fightBatch(const std::vector<std::string>& args, std::ostream& out, std::ostream& timing);
int fightArchetypes(const std::vector<std::string>& args, std::ostream& out);

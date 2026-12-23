#pragma once
#include "tac.hpp"

namespace mc {
// Rewrite only the lowered, type-checked program.
void optimize(ProgramIR& ir);
}

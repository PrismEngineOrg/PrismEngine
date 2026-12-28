#pragma once

#include "prism/anim/ast.hpp"
#include "prism/anim/bytecode.hpp"
#include "prism/anim/schema.hpp"
#include "prism/core/binary.hpp"
#include <vector>

namespace prism::anim {

/// Compiles a validated PasProgram into a list of CompiledAnim bytecode units.
Result<std::vector<CompiledAnim>> CompilePas(const PasProgram& program,
                                             const Schema& schema = Schema::Default());

} // namespace prism::anim

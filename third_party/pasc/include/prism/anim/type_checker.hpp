#pragma once

#include "prism/anim/ast.hpp"
#include "prism/anim/schema.hpp"
#include "prism/core/binary.hpp"

namespace prism::anim {

/// Validates types, property accesses, and easings against the given Schema.
Result<void> TypeCheckPas(PasProgram& program, const Schema& schema = Schema::Default());

} // namespace prism::anim

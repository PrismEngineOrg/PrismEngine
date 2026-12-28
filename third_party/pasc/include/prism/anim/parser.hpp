#pragma once

#include "prism/anim/ast.hpp"
#include "prism/anim/lexer.hpp"
#include "prism/core/binary.hpp"
#include <span>

namespace prism::anim {

/// Parses a token stream into a `.pas` AST.
Result<PasProgram> ParsePas(std::span<const Token> tokens);

} // namespace prism::anim

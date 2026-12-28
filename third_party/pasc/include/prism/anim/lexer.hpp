#pragma once

#include "prism/core/binary.hpp"
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace prism::anim {

enum class TokenKind : uint8_t {
    Eof = 0,
    Identifier,
    IntLiteral,
    FloatLiteral,
    StringLiteral,
    // Keywords
    KwMeta,
    KwAnim,
    KwLet,
    KwGet,
    KwCreate,
    KwDelete,
    KwWait,
    KwSpawn,
    KwIf,
    KwElse,
    KwTrue,
    KwFalse,
    KwLerp,
    KwEase,
    KwBone,
    KwVec2,
    KwVec3,
    KwQuat,
    // Punctuation
    LBrace,
    RBrace,
    LParen,
    RParen,
    LAngle,
    RAngle,
    Dot,
    Comma,
    Colon,
    Semicolon,
    Equal,
    EqualEqual,
    BangEqual,
    Plus,
    Minus,
    Star,
    Slash,
};

struct Token {
    TokenKind kind = TokenKind::Eof;
    std::string text;
    std::string unitSuffix; // e.g. "s", "ms", "f", "deg"
    uint32_t line = 1;
    uint32_t column = 1;
};

/// Lexes `.pas` source text into a token stream.
Result<std::vector<Token>> LexPas(std::string_view source);

} // namespace prism::anim

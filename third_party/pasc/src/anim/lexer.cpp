#include "prism/anim/lexer.hpp"
#include <cctype>

namespace prism::anim {

namespace {

TokenKind KeywordOrIdent(std::string_view s) {
    if (s == "meta") return TokenKind::KwMeta;
    if (s == "anim") return TokenKind::KwAnim;
    if (s == "let") return TokenKind::KwLet;
    if (s == "get") return TokenKind::KwGet;
    if (s == "create") return TokenKind::KwCreate;
    if (s == "delete") return TokenKind::KwDelete;
    if (s == "wait") return TokenKind::KwWait;
    if (s == "spawn") return TokenKind::KwSpawn;
    if (s == "if") return TokenKind::KwIf;
    if (s == "else") return TokenKind::KwElse;
    if (s == "true") return TokenKind::KwTrue;
    if (s == "false") return TokenKind::KwFalse;
    if (s == "lerp") return TokenKind::KwLerp;
    if (s == "ease") return TokenKind::KwEase;
    if (s == "bone") return TokenKind::KwBone;
    if (s == "vec2") return TokenKind::KwVec2;
    if (s == "vec3") return TokenKind::KwVec3;
    if (s == "quat") return TokenKind::KwQuat;
    return TokenKind::Identifier;
}

} // namespace

Result<std::vector<Token>> LexPas(std::string_view source) {
    std::vector<Token> tokens;
    size_t i = 0;
    uint32_t line = 1;
    uint32_t col = 1;

    auto advance = [&](size_t n = 1) {
        for (size_t k = 0; k < n && i < source.size(); ++k) {
            if (source[i] == '\n') {
                ++line;
                col = 1;
            } else {
                ++col;
            }
            ++i;
        }
    };

    while (i < source.size()) {
        char c = source[i];
        if (std::isspace(static_cast<unsigned char>(c))) {
            advance();
            continue;
        }

        // Line comment
        if (c == '/' && i + 1 < source.size() && source[i + 1] == '/') {
            while (i < source.size() && source[i] != '\n') advance();
            continue;
        }

        // Block comment
        if (c == '/' && i + 1 < source.size() && source[i + 1] == '*') {
            uint32_t startLine = line;
            uint32_t startCol = col;
            advance(2);
            bool closed = false;
            while (i + 1 < source.size()) {
                if (source[i] == '*' && source[i + 1] == '/') {
                    advance(2);
                    closed = true;
                    break;
                }
                advance();
            }
            if (!closed) {
                return std::unexpected(Error{"Unterminated block comment", startLine, startCol});
            }
            continue;
        }

        uint32_t tokLine = line;
        uint32_t tokCol = col;

        // String literal
        if (c == '"') {
            advance();
            std::string str;
            bool closed = false;
            while (i < source.size()) {
                if (source[i] == '"') {
                    advance();
                    closed = true;
                    break;
                }
                if (source[i] == '\\' && i + 1 < source.size()) {
                    advance();
                    char esc = source[i];
                    if (esc == 'n') str.push_back('\n');
                    else if (esc == 't') str.push_back('\t');
                    else str.push_back(esc);
                    advance();
                } else {
                    str.push_back(source[i]);
                    advance();
                }
            }
            if (!closed) {
                return std::unexpected(Error{"Unterminated string literal", tokLine, tokCol});
            }
            tokens.push_back({TokenKind::StringLiteral, std::move(str), "", tokLine, tokCol});
            continue;
        }

        // Number literal (with optional unit suffix: s, ms, f, deg)
        if (std::isdigit(static_cast<unsigned char>(c))) {
            std::string num;
            bool isFloat = false;
            while (i < source.size() && (std::isdigit(static_cast<unsigned char>(source[i])) || source[i] == '.')) {
                if (source[i] == '.') {
                    if (isFloat) break;
                    isFloat = true;
                }
                num.push_back(source[i]);
                advance();
            }
            std::string suffix;
            if (i < source.size() && std::isalpha(static_cast<unsigned char>(source[i]))) {
                while (i < source.size() && std::isalpha(static_cast<unsigned char>(source[i]))) {
                    suffix.push_back(source[i]);
                    advance();
                }
                if (suffix != "s" && suffix != "ms" && suffix != "f" && suffix != "deg") {
                    return std::unexpected(Error{"Unknown numeric unit suffix: " + suffix, tokLine, tokCol});
                }
            }
            tokens.push_back({isFloat ? TokenKind::FloatLiteral : TokenKind::IntLiteral,
                              std::move(num), std::move(suffix), tokLine, tokCol});
            continue;
        }

        // Identifier or keyword
        if (std::isalpha(static_cast<unsigned char>(c)) || c == '_') {
            std::string ident;
            while (i < source.size() &&
                   (std::isalnum(static_cast<unsigned char>(source[i])) || source[i] == '_')) {
                ident.push_back(source[i]);
                advance();
            }
            TokenKind kind = KeywordOrIdent(ident);
            tokens.push_back({kind, std::move(ident), "", tokLine, tokCol});
            continue;
        }

        // Two-character operators
        if (c == '=' && i + 1 < source.size() && source[i + 1] == '=') {
            advance(2);
            tokens.push_back({TokenKind::EqualEqual, "==", "", tokLine, tokCol});
            continue;
        }
        if (c == '!' && i + 1 < source.size() && source[i + 1] == '=') {
            advance(2);
            tokens.push_back({TokenKind::BangEqual, "!=", "", tokLine, tokCol});
            continue;
        }

        // Single-character punctuation
        TokenKind single = TokenKind::Eof;
        switch (c) {
            case '{': single = TokenKind::LBrace; break;
            case '}': single = TokenKind::RBrace; break;
            case '(': single = TokenKind::LParen; break;
            case ')': single = TokenKind::RParen; break;
            case '<': single = TokenKind::LAngle; break;
            case '>': single = TokenKind::RAngle; break;
            case '.': single = TokenKind::Dot; break;
            case ',': single = TokenKind::Comma; break;
            case ':': single = TokenKind::Colon; break;
            case ';': single = TokenKind::Semicolon; break;
            case '=': single = TokenKind::Equal; break;
            case '+': single = TokenKind::Plus; break;
            case '-': single = TokenKind::Minus; break;
            case '*': single = TokenKind::Star; break;
            case '/': single = TokenKind::Slash; break;
            default:
                return std::unexpected(Error{std::string("Unexpected character: ") + c, tokLine, tokCol});
        }
        advance();
        tokens.push_back({single, std::string(1, c), "", tokLine, tokCol});
    }

    tokens.push_back({TokenKind::Eof, "", "", line, col});
    return tokens;
}

} // namespace prism::anim

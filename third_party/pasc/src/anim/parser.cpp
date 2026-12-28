#include "prism/anim/parser.hpp"
#include <cstdlib>

namespace prism::anim {

namespace {

class Parser {
public:
    explicit Parser(std::span<const Token> tokens) : tokens_(tokens) {}

    Result<PasProgram> ParseProgram() {
        PasProgram prog;
        while (!IsAtEnd()) {
            if (Check(TokenKind::KwMeta)) {
                auto meta = ParseMeta();
                if (!meta) return std::unexpected(meta.error());
                prog.meta = *meta;
            } else if (Check(TokenKind::KwAnim)) {
                auto anim = ParseAnim();
                if (!anim) return std::unexpected(anim.error());
                prog.anims.push_back(std::move(*anim));
            } else {
                return Err("Expected 'meta' or 'anim' at top level");
            }
        }
        return prog;
    }

private:
    std::span<const Token> tokens_;
    size_t pos_ = 0;

    const Token& Peek() const { return tokens_[pos_]; }
    const Token& Prev() const { return tokens_[pos_ - 1]; }
    bool IsAtEnd() const { return Peek().kind == TokenKind::Eof; }
    bool Check(TokenKind k) const { return !IsAtEnd() && Peek().kind == k; }

    const Token& Advance() {
        if (!IsAtEnd()) ++pos_;
        return Prev();
    }

    bool Match(TokenKind k) {
        if (Check(k)) {
            Advance();
            return true;
        }
        return false;
    }

    std::unexpected<Error> Err(const std::string& msg) const {
        return std::unexpected(Error{msg, Peek().line, Peek().column});
    }

    Result<Token> Expect(TokenKind k, const std::string& msg) {
        if (Check(k)) return Advance();
        return Err(msg);
    }

    Result<MetaBlock> ParseMeta() {
        Advance(); // meta
        if (!Expect(TokenKind::LBrace, "Expected '{' after 'meta'")) return std::unexpected(Error{"Expected '{' after 'meta'", Peek().line, Peek().column});
        MetaBlock meta;
        while (!Check(TokenKind::RBrace) && !IsAtEnd()) {
            auto key = Expect(TokenKind::Identifier, "Expected metadata key");
            if (!key) return std::unexpected(key.error());
            if (!Expect(TokenKind::Colon, "Expected ':' after metadata key")) return std::unexpected(Error{"Expected ':'", Peek().line, Peek().column});
            if (key->text == "space") {
                auto val = Expect(TokenKind::StringLiteral, "Expected string for 'space'");
                if (!val) return std::unexpected(val.error());
                meta.space = val->text;
            } else if (key->text == "fps") {
                auto val = Expect(TokenKind::IntLiteral, "Expected integer for 'fps'");
                if (!val) return std::unexpected(val.error());
                meta.fps = static_cast<uint32_t>(std::stoul(val->text));
            } else if (key->text == "version") {
                auto val = Expect(TokenKind::IntLiteral, "Expected integer for 'version'");
                if (!val) return std::unexpected(val.error());
                meta.version = static_cast<uint32_t>(std::stoul(val->text));
            } else {
                return std::unexpected(Error{"Unknown metadata key: " + key->text, key->line, key->column});
            }
            Match(TokenKind::Comma);
        }
        if (!Expect(TokenKind::RBrace, "Expected '}' closing meta block")) return std::unexpected(Error{"Expected '}'", Peek().line, Peek().column});
        return meta;
    }

    Result<AnimDecl> ParseAnim() {
        Token kw = Advance(); // anim
        auto name = Expect(TokenKind::Identifier, "Expected animation name");
        if (!name) return std::unexpected(name.error());
        if (!Expect(TokenKind::LParen, "Expected '(' after animation name")) return Err("Expected '('");

        AnimDecl decl;
        decl.name = name->text;
        decl.loc = {kw.line, kw.column};

        while (!Check(TokenKind::RParen) && !IsAtEnd()) {
            auto pname = Expect(TokenKind::Identifier, "Expected parameter name");
            if (!pname) return std::unexpected(pname.error());
            if (!Expect(TokenKind::Colon, "Expected ':' after parameter name")) return Err("Expected ':'");
            auto ptype = Expect(TokenKind::Identifier, "Expected parameter type");
            if (!ptype) return std::unexpected(ptype.error());
            decl.params.push_back({pname->text, ptype->text, TypeId::Unknown, {pname->line, pname->column}});
            if (!Match(TokenKind::Comma)) break;
        }
        if (!Expect(TokenKind::RParen, "Expected ')' after parameters")) return Err("Expected ')'");

        auto body = ParseBlock();
        if (!body) return std::unexpected(body.error());
        decl.body = std::move(*body);
        return decl;
    }

    Result<std::vector<StmtPtr>> ParseBlock() {
        if (!Expect(TokenKind::LBrace, "Expected '{'")) return Err("Expected '{'");
        std::vector<StmtPtr> stmts;
        while (!Check(TokenKind::RBrace) && !IsAtEnd()) {
            auto s = ParseStmt();
            if (!s) return std::unexpected(s.error());
            stmts.push_back(std::move(*s));
            Match(TokenKind::Semicolon);
        }
        if (!Expect(TokenKind::RBrace, "Expected '}'")) return Err("Expected '}'");
        return stmts;
    }

    Result<StmtPtr> ParseStmt() {
        SourceLoc loc{Peek().line, Peek().column};
        if (Match(TokenKind::KwLet)) {
            auto name = Expect(TokenKind::Identifier, "Expected variable name");
            if (!name) return std::unexpected(name.error());
            if (!Expect(TokenKind::Equal, "Expected '=' in let statement")) return Err("Expected '='");
            auto init = ParseExpr();
            if (!init) return std::unexpected(init.error());
            auto stmt = std::make_unique<Stmt>();
            stmt->loc = loc;
            stmt->node = LetStmt{name->text, std::move(*init)};
            return stmt;
        }
        if (Match(TokenKind::KwDelete)) {
            auto target = Expect(TokenKind::Identifier, "Expected variable name after 'delete'");
            if (!target) return std::unexpected(target.error());
            auto stmt = std::make_unique<Stmt>();
            stmt->loc = loc;
            stmt->node = DeleteStmt{target->text};
            return stmt;
        }
        if (Match(TokenKind::KwWait)) {
            auto dur = ParseDuration();
            if (!dur) return std::unexpected(dur.error());
            auto stmt = std::make_unique<Stmt>();
            stmt->loc = loc;
            stmt->node = WaitStmt{*dur};
            return stmt;
        }
        if (Match(TokenKind::KwSpawn)) {
            auto body = ParseBlock();
            if (!body) return std::unexpected(body.error());
            auto stmt = std::make_unique<Stmt>();
            stmt->loc = loc;
            stmt->node = SpawnStmt{std::move(*body)};
            return stmt;
        }
        if (Match(TokenKind::KwIf)) {
            auto cond = ParseExpr();
            if (!cond) return std::unexpected(cond.error());
            auto thenBody = ParseBlock();
            if (!thenBody) return std::unexpected(thenBody.error());
            std::vector<StmtPtr> elseBody;
            if (Match(TokenKind::KwElse)) {
                auto eb = ParseBlock();
                if (!eb) return std::unexpected(eb.error());
                elseBody = std::move(*eb);
            }
            auto stmt = std::make_unique<Stmt>();
            stmt->loc = loc;
            stmt->node = IfStmt{std::move(*cond), std::move(*thenBody), std::move(elseBody)};
            return stmt;
        }
        if (Check(TokenKind::Identifier)) {
            auto target = Advance();
            if (!Expect(TokenKind::Dot, "Expected '.' after identifier")) return Err("Expected '.'");
            std::optional<std::string> boneName;
            if (Match(TokenKind::KwBone)) {
                if (!Expect(TokenKind::LParen, "Expected '(' after 'bone'")) return Err("Expected '('");
                auto bname = Expect(TokenKind::StringLiteral, "Expected bone name string");
                if (!bname) return std::unexpected(bname.error());
                if (!Expect(TokenKind::RParen, "Expected ')' after bone name")) return Err("Expected ')'");
                if (!Expect(TokenKind::Dot, "Expected '.' after bone(...)")) return Err("Expected '.'");
                boneName = bname->text;
            }
            auto prop = Expect(TokenKind::Identifier, "Expected property name");
            if (!prop) return std::unexpected(prop.error());
            if (!Expect(TokenKind::Equal, "Expected '=' in property assignment")) return Err("Expected '='");
            auto val = ParseExpr();
            if (!val) return std::unexpected(val.error());
            auto stmt = std::make_unique<Stmt>();
            stmt->loc = loc;
            stmt->node = PropAssignStmt{target.text, boneName, prop->text, std::move(*val), PropId::Unknown};
            return stmt;
        }
        return Err("Unexpected token in statement: " + Peek().text);
    }

    Result<Duration> ParseDuration() {
        if (!Check(TokenKind::IntLiteral) && !Check(TokenKind::FloatLiteral)) {
            return Err("Expected duration number");
        }
        Token tok = Advance();
        double val = std::stod(tok.text);
        DurationUnit unit = DurationUnit::Seconds;
        if (tok.unitSuffix == "s" || tok.unitSuffix.empty()) {
            unit = DurationUnit::Seconds;
        } else if (tok.unitSuffix == "ms") {
            unit = DurationUnit::Milliseconds;
        } else if (tok.unitSuffix == "f") {
            unit = DurationUnit::Frames;
        } else {
            return std::unexpected(Error{"Invalid duration unit: " + tok.unitSuffix, tok.line, tok.column});
        }
        return Duration{val, unit};
    }

    Result<ExprPtr> ParseExpr() { return ParseEquality(); }

    Result<ExprPtr> ParseEquality() {
        auto lhs = ParseAdditive();
        if (!lhs) return lhs;
        while (Check(TokenKind::EqualEqual) || Check(TokenKind::BangEqual)) {
            Token op = Advance();
            auto rhs = ParseAdditive();
            if (!rhs) return rhs;
            auto e = std::make_unique<Expr>();
            e->loc = (*lhs)->loc;
            e->node = BinaryExpr{op.text, std::move(*lhs), std::move(*rhs)};
            lhs = std::move(e);
        }
        return lhs;
    }

    Result<ExprPtr> ParseAdditive() {
        auto lhs = ParsePrimary();
        if (!lhs) return lhs;
        while (Check(TokenKind::Plus) || Check(TokenKind::Minus)) {
            Token op = Advance();
            auto rhs = ParsePrimary();
            if (!rhs) return rhs;
            auto e = std::make_unique<Expr>();
            e->loc = (*lhs)->loc;
            e->node = BinaryExpr{op.text, std::move(*lhs), std::move(*rhs)};
            lhs = std::move(e);
        }
        return lhs;
    }

    Result<ExprPtr> ParsePrimary() {
        SourceLoc loc{Peek().line, Peek().column};
        if (Match(TokenKind::Minus)) {
            auto inner = ParsePrimary();
            if (!inner) return inner;
            if (auto* lit = std::get_if<LiteralExpr>(&(*inner)->node)) {
                if (auto* iv = std::get_if<int64_t>(&lit->value)) {
                    lit->value = -(*iv);
                    return inner;
                }
                if (auto* dv = std::get_if<double>(&lit->value)) {
                    lit->value = -(*dv);
                    return inner;
                }
            }
            return Err("Unary '-' only supported on numeric literals");
        }
        if (Match(TokenKind::KwTrue)) {
            auto e = std::make_unique<Expr>();
            e->loc = loc;
            e->node = LiteralExpr{Value{true}, ""};
            return e;
        }
        if (Match(TokenKind::KwFalse)) {
            auto e = std::make_unique<Expr>();
            e->loc = loc;
            e->node = LiteralExpr{Value{false}, ""};
            return e;
        }
        if (Check(TokenKind::IntLiteral)) {
            Token t = Advance();
            auto e = std::make_unique<Expr>();
            e->loc = loc;
            if (t.unitSuffix == "deg") {
                double rad = std::stod(t.text) * 3.14159265358979323846 / 180.0;
                e->node = LiteralExpr{Value{rad}, ""};
            } else {
                e->node = LiteralExpr{Value{static_cast<int64_t>(std::stoll(t.text))}, ""};
            }
            return e;
        }
        if (Check(TokenKind::FloatLiteral)) {
            Token t = Advance();
            double v = std::stod(t.text);
            if (t.unitSuffix == "deg") {
                v = v * 3.14159265358979323846 / 180.0;
            }
            auto e = std::make_unique<Expr>();
            e->loc = loc;
            e->node = LiteralExpr{Value{v}, ""};
            return e;
        }
        if (Check(TokenKind::StringLiteral)) {
            Token t = Advance();
            auto e = std::make_unique<Expr>();
            e->loc = loc;
            e->node = LiteralExpr{Value{StringId{0}}, t.text};
            return e;
        }
        if (Match(TokenKind::KwVec2)) {
            if (!Expect(TokenKind::LParen, "Expected '('")) return Err("Expected '('");
            auto x = ParseExpr(); if (!x) return x;
            if (!Expect(TokenKind::Comma, "Expected ','")) return Err("Expected ','");
            auto y = ParseExpr(); if (!y) return y;
            if (!Expect(TokenKind::RParen, "Expected ')'")) return Err("Expected ')'");
            auto e = std::make_unique<Expr>();
            e->loc = loc;
            e->node = Vec2Expr{std::move(*x), std::move(*y)};
            return e;
        }
        if (Match(TokenKind::KwVec3)) {
            if (!Expect(TokenKind::LParen, "Expected '('")) return Err("Expected '('");
            auto x = ParseExpr(); if (!x) return x;
            if (!Expect(TokenKind::Comma, "Expected ','")) return Err("Expected ','");
            auto y = ParseExpr(); if (!y) return y;
            if (!Expect(TokenKind::Comma, "Expected ','")) return Err("Expected ','");
            auto z = ParseExpr(); if (!z) return z;
            if (!Expect(TokenKind::RParen, "Expected ')'")) return Err("Expected ')'");
            auto e = std::make_unique<Expr>();
            e->loc = loc;
            e->node = Vec3Expr{std::move(*x), std::move(*y), std::move(*z)};
            return e;
        }
        if (Match(TokenKind::KwQuat)) {
            if (!Expect(TokenKind::LParen, "Expected '('")) return Err("Expected '('");
            auto x = ParseExpr(); if (!x) return x;
            if (!Expect(TokenKind::Comma, "Expected ','")) return Err("Expected ','");
            auto y = ParseExpr(); if (!y) return y;
            if (!Expect(TokenKind::Comma, "Expected ','")) return Err("Expected ','");
            auto z = ParseExpr(); if (!z) return z;
            if (!Expect(TokenKind::Comma, "Expected ','")) return Err("Expected ','");
            auto w = ParseExpr(); if (!w) return w;
            if (!Expect(TokenKind::RParen, "Expected ')'")) return Err("Expected ')'");
            auto e = std::make_unique<Expr>();
            e->loc = loc;
            e->node = QuatExpr{std::move(*x), std::move(*y), std::move(*z), std::move(*w)};
            return e;
        }
        if (Match(TokenKind::KwGet) || Match(TokenKind::KwCreate)) {
            bool isCreate = (Prev().kind == TokenKind::KwCreate);
            if (!Expect(TokenKind::LAngle, "Expected '<'")) return Err("Expected '<'");
            auto typeTok = Expect(TokenKind::Identifier, "Expected type name");
            if (!typeTok) return std::unexpected(typeTok.error());
            if (!Expect(TokenKind::RAngle, "Expected '>'")) return Err("Expected '>'");
            if (!Expect(TokenKind::LParen, "Expected '('")) return Err("Expected '('");
            auto nameTok = Expect(TokenKind::StringLiteral, "Expected object name string");
            if (!nameTok) return std::unexpected(nameTok.error());
            if (!Expect(TokenKind::RParen, "Expected ')'")) return Err("Expected ')'");
            auto e = std::make_unique<Expr>();
            e->loc = loc;
            if (isCreate) e->node = CreateExpr{typeTok->text, nameTok->text};
            else e->node = GetExpr{typeTok->text, nameTok->text};
            return e;
        }
        if (Match(TokenKind::KwLerp)) {
            if (!Expect(TokenKind::LParen, "Expected '('")) return Err("Expected '('");
            auto from = ParseExpr(); if (!from) return from;
            if (!Expect(TokenKind::Comma, "Expected ','")) return Err("Expected ','");
            auto to = ParseExpr(); if (!to) return to;
            if (!Expect(TokenKind::Comma, "Expected ','")) return Err("Expected ','");
            auto dur = ParseDuration(); if (!dur) return std::unexpected(dur.error());
            std::string easing = "linear";
            if (Match(TokenKind::Comma)) {
                auto easeTok = Expect(TokenKind::Identifier, "Expected easing name");
                if (!easeTok) return std::unexpected(easeTok.error());
                easing = easeTok->text;
            }
            if (!Expect(TokenKind::RParen, "Expected ')'")) return Err("Expected ')'");
            auto e = std::make_unique<Expr>();
            e->loc = loc;
            e->node = LerpExpr{std::move(*from), std::move(*to), *dur, easing};
            return e;
        }
        if (Check(TokenKind::Identifier)) {
            Token t = Advance();
            auto e = std::make_unique<Expr>();
            e->loc = loc;
            e->node = VarExpr{t.text};
            return e;
        }
        if (Match(TokenKind::LParen)) {
            auto inner = ParseExpr();
            if (!inner) return inner;
            if (!Expect(TokenKind::RParen, "Expected ')'")) return Err("Expected ')'");
            return inner;
        }
        return Err("Unexpected token in expression: " + Peek().text);
    }
};

} // namespace

Result<PasProgram> ParsePas(std::span<const Token> tokens) {
    Parser p(tokens);
    return p.ParseProgram();
}

} // namespace prism::anim

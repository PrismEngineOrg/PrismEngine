#pragma once

#include "prism/anim/schema.hpp"
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <variant>
#include <vector>

namespace prism::anim {

struct SourceLoc {
    uint32_t line = 1;
    uint32_t column = 1;
};

enum class DurationUnit : uint8_t {
    Seconds,
    Milliseconds,
    Frames,
};

struct Duration {
    double value = 0.0;
    DurationUnit unit = DurationUnit::Seconds;
};

struct Expr;
using ExprPtr = std::unique_ptr<Expr>;

struct LiteralExpr {
    Value value;
    std::string stringValue; // populated when value is StringId
};

struct VarExpr {
    std::string name;
};

struct Vec2Expr {
    ExprPtr x, y;
};

struct Vec3Expr {
    ExprPtr x, y, z;
};

struct QuatExpr {
    ExprPtr x, y, z, w;
};

struct GetExpr {
    std::string typeName;
    std::string objectName;
};

struct CreateExpr {
    std::string typeName;
    std::string objectName;
};

struct LerpExpr {
    ExprPtr from;
    ExprPtr to;
    Duration duration;
    std::string easingName;
};

struct BinaryExpr {
    std::string op;
    ExprPtr lhs;
    ExprPtr rhs;
};

struct Expr {
    SourceLoc loc;
    std::variant<
        LiteralExpr,
        VarExpr,
        Vec2Expr,
        Vec3Expr,
        QuatExpr,
        GetExpr,
        CreateExpr,
        LerpExpr,
        BinaryExpr
    > node;
};

struct Stmt;
using StmtPtr = std::unique_ptr<Stmt>;

struct LetStmt {
    std::string name;
    ExprPtr init;
};

struct DeleteStmt {
    std::string targetVar;
};

struct PropAssignStmt {
    std::string targetVar;
    std::optional<std::string> boneName;
    std::string propName;
    ExprPtr value;
    // Resolved by type-checker:
    PropId resolvedProp = PropId::Unknown;
};

struct WaitStmt {
    Duration duration;
};

struct SpawnStmt {
    std::vector<StmtPtr> body;
};

struct IfStmt {
    ExprPtr condition;
    std::vector<StmtPtr> thenBody;
    std::vector<StmtPtr> elseBody;
};

struct Stmt {
    SourceLoc loc;
    std::variant<
        LetStmt,
        DeleteStmt,
        PropAssignStmt,
        WaitStmt,
        SpawnStmt,
        IfStmt
    > node;
};

struct ParamDecl {
    std::string name;
    std::string typeName;
    TypeId resolvedType = TypeId::Unknown;
    SourceLoc loc;
};

struct AnimDecl {
    std::string name;
    std::vector<ParamDecl> params;
    std::vector<StmtPtr> body;
    SourceLoc loc;
};

struct MetaBlock {
    std::string space = "2D";
    uint32_t fps = 60;
    uint32_t version = 1;
};

struct PasProgram {
    MetaBlock meta;
    std::vector<AnimDecl> anims;
};

} // namespace prism::anim

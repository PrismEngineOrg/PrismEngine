#include "prism/anim/type_checker.hpp"
#include <unordered_map>

namespace prism::anim {

namespace {

bool IsNumeric(ValueType t) {
    return t == ValueType::Int || t == ValueType::Float;
}

bool IsCompatible(ValueType expected, ValueType actual) {
    if (expected == actual) return true;
    if (expected == ValueType::Float && actual == ValueType::Int) return true;
    return false;
}

Result<ValueType> InferExprType(const Expr& expr,
                                const std::unordered_map<std::string, TypeId>& vars,
                                const Schema& schema) {
    return std::visit([&](const auto& node) -> Result<ValueType> {
        using T = std::decay_t<decltype(node)>;
        if constexpr (std::is_same_v<T, LiteralExpr>) {
            return GetValueType(node.value);
        } else if constexpr (std::is_same_v<T, VarExpr>) {
            if (!vars.contains(node.name)) {
                return std::unexpected(Error{"Undefined variable: " + node.name, expr.loc.line, expr.loc.column});
            }
            return ValueType::Null; // Object handle
        } else if constexpr (std::is_same_v<T, Vec2Expr>) {
            auto tx = InferExprType(*node.x, vars, schema); if (!tx) return tx;
            auto ty = InferExprType(*node.y, vars, schema); if (!ty) return ty;
            if (!IsNumeric(*tx) || !IsNumeric(*ty)) {
                return std::unexpected(Error{"vec2 components must be numeric", expr.loc.line, expr.loc.column});
            }
            return ValueType::Vec2;
        } else if constexpr (std::is_same_v<T, Vec3Expr>) {
            auto tx = InferExprType(*node.x, vars, schema); if (!tx) return tx;
            auto ty = InferExprType(*node.y, vars, schema); if (!ty) return ty;
            auto tz = InferExprType(*node.z, vars, schema); if (!tz) return tz;
            if (!IsNumeric(*tx) || !IsNumeric(*ty) || !IsNumeric(*tz)) {
                return std::unexpected(Error{"vec3 components must be numeric", expr.loc.line, expr.loc.column});
            }
            return ValueType::Vec3;
        } else if constexpr (std::is_same_v<T, QuatExpr>) {
            auto tx = InferExprType(*node.x, vars, schema); if (!tx) return tx;
            auto ty = InferExprType(*node.y, vars, schema); if (!ty) return ty;
            auto tz = InferExprType(*node.z, vars, schema); if (!tz) return tz;
            auto tw = InferExprType(*node.w, vars, schema); if (!tw) return tw;
            if (!IsNumeric(*tx) || !IsNumeric(*ty) || !IsNumeric(*tz) || !IsNumeric(*tw)) {
                return std::unexpected(Error{"quat components must be numeric", expr.loc.line, expr.loc.column});
            }
            return ValueType::Quat;
        } else if constexpr (std::is_same_v<T, LerpExpr>) {
            auto tf = InferExprType(*node.from, vars, schema); if (!tf) return tf;
            auto tt = InferExprType(*node.to, vars, schema); if (!tt) return tt;
            if (!IsCompatible(*tf, *tt) && !IsCompatible(*tt, *tf)) {
                return std::unexpected(Error{"lerp 'from' and 'to' types do not match", expr.loc.line, expr.loc.column});
            }
            if (!schema.FindEasing(node.easingName)) {
                return std::unexpected(Error{"Unknown easing function: " + node.easingName, expr.loc.line, expr.loc.column});
            }
            return (*tf == ValueType::Int && *tt == ValueType::Float) ? ValueType::Float : *tf;
        } else if constexpr (std::is_same_v<T, BinaryExpr>) {
            auto tl = InferExprType(*node.lhs, vars, schema); if (!tl) return tl;
            auto tr = InferExprType(*node.rhs, vars, schema); if (!tr) return tr;
            if (node.op == "==" || node.op == "!=") {
                return ValueType::Bool;
            }
            if (IsNumeric(*tl) && IsNumeric(*tr)) {
                return (*tl == ValueType::Float || *tr == ValueType::Float) ? ValueType::Float : ValueType::Int;
            }
            return std::unexpected(Error{"Invalid binary operation", expr.loc.line, expr.loc.column});
        } else {
            return ValueType::Null;
        }
    }, expr.node);
}

Result<void> CheckStmts(std::vector<StmtPtr>& stmts,
                        std::unordered_map<std::string, TypeId>& vars,
                        const Schema& schema) {
    for (auto& stmt : stmts) {
        auto res = std::visit([&](auto& node) -> Result<void> {
            using T = std::decay_t<decltype(node)>;
            if constexpr (std::is_same_v<T, LetStmt>) {
                if (auto* g = std::get_if<GetExpr>(&node.init->node)) {
                    auto tid = schema.FindType(g->typeName);
                    if (!tid) return std::unexpected(Error{"Unknown type: " + g->typeName, stmt->loc.line, stmt->loc.column});
                    vars[node.name] = *tid;
                } else if (auto* c = std::get_if<CreateExpr>(&node.init->node)) {
                    auto tid = schema.FindType(c->typeName);
                    if (!tid) return std::unexpected(Error{"Unknown type: " + c->typeName, stmt->loc.line, stmt->loc.column});
                    vars[node.name] = *tid;
                } else {
                    return std::unexpected(Error{"'let' initializer must be get<T>(...) or create<T>(...)", stmt->loc.line, stmt->loc.column});
                }
                return {};
            } else if constexpr (std::is_same_v<T, DeleteStmt>) {
                if (!vars.contains(node.targetVar)) {
                    return std::unexpected(Error{"Undefined variable in delete: " + node.targetVar, stmt->loc.line, stmt->loc.column});
                }
                return {};
            } else if constexpr (std::is_same_v<T, PropAssignStmt>) {
                auto it = vars.find(node.targetVar);
                if (it == vars.end()) {
                    return std::unexpected(Error{"Undefined variable: " + node.targetVar, stmt->loc.line, stmt->loc.column});
                }
                TypeId objType = it->second;
                if (node.boneName.has_value()) {
                    if (objType != TypeId::Rig) {
                        return std::unexpected(Error{"bone(...) is only valid on Rig objects", stmt->loc.line, stmt->loc.column});
                    }
                    // Bones use Node3D transform properties
                    objType = TypeId::Node3D;
                }
                auto propDef = schema.FindProperty(objType, node.propName);
                if (!propDef) {
                    return std::unexpected(Error{"Invalid property '" + node.propName + "' for object '" + node.targetVar + "'", stmt->loc.line, stmt->loc.column});
                }
                node.resolvedProp = propDef->id;
                auto valType = InferExprType(*node.value, vars, schema);
                if (!valType) return std::unexpected(valType.error());
                if (!IsCompatible(propDef->type, *valType)) {
                    return std::unexpected(Error{"Type mismatch assigning to property '" + node.propName + "'", stmt->loc.line, stmt->loc.column});
                }
                return {};
            } else if constexpr (std::is_same_v<T, WaitStmt>) {
                return {};
            } else if constexpr (std::is_same_v<T, SpawnStmt>) {
                auto childVars = vars;
                return CheckStmts(node.body, childVars, schema);
            } else if constexpr (std::is_same_v<T, IfStmt>) {
                auto condType = InferExprType(*node.condition, vars, schema);
                if (!condType) return std::unexpected(condType.error());
                if (*condType != ValueType::Bool) {
                    return std::unexpected(Error{"if condition must be boolean", stmt->loc.line, stmt->loc.column});
                }
                auto thenVars = vars;
                auto r1 = CheckStmts(node.thenBody, thenVars, schema);
                if (!r1) return r1;
                auto elseVars = vars;
                return CheckStmts(node.elseBody, elseVars, schema);
            }
        }, stmt->node);
        if (!res) return res;
    }
    return {};
}

} // namespace

Result<void> TypeCheckPas(PasProgram& program, const Schema& schema) {
    for (auto& anim : program.anims) {
        std::unordered_map<std::string, TypeId> vars;
        for (auto& p : anim.params) {
            auto tid = schema.FindType(p.typeName);
            if (!tid) {
                return std::unexpected(Error{"Unknown parameter type: " + p.typeName, p.loc.line, p.loc.column});
            }
            p.resolvedType = *tid;
            vars[p.name] = *tid;
        }
        auto res = CheckStmts(anim.body, vars, schema);
        if (!res) return res;
    }
    return {};
}

} // namespace prism::anim

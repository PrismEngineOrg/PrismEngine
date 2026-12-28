#include "prism/anim/compiler.hpp"
#include <unordered_map>

namespace prism::anim {

namespace {

class AnimCompiler {
public:
    AnimCompiler(uint32_t fps, const Schema& schema) : fps_(fps), schema_(schema) {}

    Result<CompiledAnim> Compile(const AnimDecl& decl) {
        anim_.name = decl.name;
        anim_.fps = fps_;

        for (const auto& p : decl.params) {
            anim_.paramTypes.push_back(p.resolvedType);
            AllocSlot(p.name);
        }

        auto res = CompileStmts(decl.body);
        if (!res) return std::unexpected(res.error());

        Instruction endInstr;
        endInstr.op = Opcode::END_FIBER;
        anim_.instructions.push_back(endInstr);
        return std::move(anim_);
    }

private:
    uint32_t fps_;
    const Schema& schema_;
    CompiledAnim anim_;
    std::unordered_map<std::string, uint16_t> slots_;
    std::unordered_map<std::string, uint32_t> stringPool_;

    uint16_t AllocSlot(const std::string& name) {
        auto it = slots_.find(name);
        if (it != slots_.end()) return it->second;
        uint16_t id = static_cast<uint16_t>(slots_.size());
        slots_[name] = id;
        return id;
    }

    uint32_t InternString(const std::string& s) {
        auto it = stringPool_.find(s);
        if (it != stringPool_.end()) return it->second;
        uint32_t idx = static_cast<uint32_t>(anim_.stringTable.size());
        anim_.stringTable.push_back(s);
        stringPool_[s] = idx;
        return idx;
    }

    float DurationToSeconds(const Duration& d) const {
        switch (d.unit) {
            case DurationUnit::Seconds: return static_cast<float>(d.value);
            case DurationUnit::Milliseconds: return static_cast<float>(d.value / 1000.0);
            case DurationUnit::Frames: return static_cast<float>(d.value / static_cast<double>(fps_));
        }
        return 0.0f;
    }

    Result<Value> EvalConst(const Expr& expr) {
        return std::visit([&](const auto& node) -> Result<Value> {
            using T = std::decay_t<decltype(node)>;
            if constexpr (std::is_same_v<T, LiteralExpr>) {
                if (std::holds_alternative<StringId>(node.value)) {
                    return Value{StringId{InternString(node.stringValue)}};
                }
                return node.value;
            } else if constexpr (std::is_same_v<T, Vec2Expr>) {
                auto vx = EvalConst(*node.x); if (!vx) return vx;
                auto vy = EvalConst(*node.y); if (!vy) return vy;
                return Value{Vec2{ToFloat(*vx), ToFloat(*vy)}};
            } else if constexpr (std::is_same_v<T, Vec3Expr>) {
                auto vx = EvalConst(*node.x); if (!vx) return vx;
                auto vy = EvalConst(*node.y); if (!vy) return vy;
                auto vz = EvalConst(*node.z); if (!vz) return vz;
                return Value{Vec3{ToFloat(*vx), ToFloat(*vy), ToFloat(*vz)}};
            } else if constexpr (std::is_same_v<T, QuatExpr>) {
                auto vx = EvalConst(*node.x); if (!vx) return vx;
                auto vy = EvalConst(*node.y); if (!vy) return vy;
                auto vz = EvalConst(*node.z); if (!vz) return vz;
                auto vw = EvalConst(*node.w); if (!vw) return vw;
                return Value{Quat{ToFloat(*vx), ToFloat(*vy), ToFloat(*vz), ToFloat(*vw)}};
            } else if constexpr (std::is_same_v<T, BinaryExpr>) {
                auto vl = EvalConst(*node.lhs); if (!vl) return vl;
                auto vr = EvalConst(*node.rhs); if (!vr) return vr;
                if (node.op == "==") return Value{*vl == *vr};
                if (node.op == "!=") return Value{*vl != *vr};
                double a = ToDouble(*vl);
                double b = ToDouble(*vr);
                if (node.op == "+") return Value{a + b};
                if (node.op == "-") return Value{a - b};
                if (node.op == "*") return Value{a * b};
                if (node.op == "/") return Value{b != 0.0 ? a / b : 0.0};
                return std::unexpected(Error{"Unsupported binary op in constant eval", expr.loc.line, expr.loc.column});
            } else {
                return std::unexpected(Error{"Expected constant expression", expr.loc.line, expr.loc.column});
            }
        }, expr.node);
    }

    static float ToFloat(const Value& v) {
        if (auto* f = std::get_if<double>(&v)) return static_cast<float>(*f);
        if (auto* i = std::get_if<int64_t>(&v)) return static_cast<float>(*i);
        return 0.0f;
    }

    static double ToDouble(const Value& v) {
        if (auto* f = std::get_if<double>(&v)) return *f;
        if (auto* i = std::get_if<int64_t>(&v)) return static_cast<double>(*i);
        return 0.0;
    }

    Result<void> CompileStmts(const std::vector<StmtPtr>& stmts) {
        for (const auto& stmt : stmts) {
            auto res = std::visit([&](const auto& node) -> Result<void> {
                using T = std::decay_t<decltype(node)>;
                if constexpr (std::is_same_v<T, LetStmt>) {
                    uint16_t slot = AllocSlot(node.name);
                    if (auto* g = std::get_if<GetExpr>(&node.init->node)) {
                        Instruction instr;
                        instr.op = Opcode::OBJ_GET;
                        instr.slot = slot;
                        instr.propOrType = static_cast<uint16_t>(*schema_.FindType(g->typeName));
                        instr.strIndex = InternString(g->objectName);
                        anim_.instructions.push_back(instr);
                    } else if (auto* c = std::get_if<CreateExpr>(&node.init->node)) {
                        Instruction instr;
                        instr.op = Opcode::OBJ_CREATE;
                        instr.slot = slot;
                        instr.propOrType = static_cast<uint16_t>(*schema_.FindType(c->typeName));
                        instr.strIndex = InternString(c->objectName);
                        anim_.instructions.push_back(instr);
                    }
                    return {};
                } else if constexpr (std::is_same_v<T, DeleteStmt>) {
                    Instruction instr;
                    instr.op = Opcode::OBJ_DELETE;
                    instr.slot = AllocSlot(node.targetVar);
                    anim_.instructions.push_back(instr);
                    return {};
                } else if constexpr (std::is_same_v<T, PropAssignStmt>) {
                    uint16_t slot = AllocSlot(node.targetVar);
                    bool isBone = node.boneName.has_value();
                    uint32_t boneIdx = isBone ? InternString(*node.boneName) : 0;

                    if (auto* lerp = std::get_if<LerpExpr>(&node.value->node)) {
                        auto fromVal = EvalConst(*lerp->from); if (!fromVal) return std::unexpected(fromVal.error());
                        auto toVal = EvalConst(*lerp->to); if (!toVal) return std::unexpected(toVal.error());
                        auto easingId = schema_.FindEasing(lerp->easingName).value_or(EasingId::Linear);

                        Instruction instr;
                        instr.op = isBone ? Opcode::BONE_TWEEN : Opcode::PROP_TWEEN;
                        instr.slot = slot;
                        instr.propOrType = static_cast<uint16_t>(node.resolvedProp);
                        instr.easing = static_cast<uint16_t>(easingId);
                        instr.strIndex = boneIdx;
                        instr.durationSec = DurationToSeconds(lerp->duration);
                        instr.fromValue = *fromVal;
                        instr.toValue = *toVal;
                        anim_.instructions.push_back(instr);
                    } else {
                        auto val = EvalConst(*node.value); if (!val) return std::unexpected(val.error());
                        Instruction instr;
                        instr.op = isBone ? Opcode::BONE_SET : Opcode::PROP_SET;
                        instr.slot = slot;
                        instr.propOrType = static_cast<uint16_t>(node.resolvedProp);
                        instr.strIndex = boneIdx;
                        instr.fromValue = *val;
                        anim_.instructions.push_back(instr);
                    }
                    return {};
                } else if constexpr (std::is_same_v<T, WaitStmt>) {
                    Instruction instr;
                    if (node.duration.unit == DurationUnit::Frames) {
                        instr.op = Opcode::WAIT_FRAMES;
                        instr.auxIndex = static_cast<uint32_t>(node.duration.value);
                    } else {
                        instr.op = Opcode::WAIT_TIME;
                        instr.durationSec = DurationToSeconds(node.duration);
                    }
                    anim_.instructions.push_back(instr);
                    return {};
                } else if constexpr (std::is_same_v<T, SpawnStmt>) {
                    size_t spawnIdx = anim_.instructions.size();
                    Instruction spawnInstr;
                    spawnInstr.op = Opcode::SPAWN_FIBER;
                    anim_.instructions.push_back(spawnInstr);

                    auto r = CompileStmts(node.body);
                    if (!r) return r;

                    Instruction endFiber;
                    endFiber.op = Opcode::END_FIBER;
                    anim_.instructions.push_back(endFiber);

                    // auxIndex = instruction index after the spawned block
                    anim_.instructions[spawnIdx].auxIndex = static_cast<uint32_t>(anim_.instructions.size());
                    return {};
                } else if constexpr (std::is_same_v<T, IfStmt>) {
                    auto condVal = EvalConst(*node.condition);
                    if (!condVal) return std::unexpected(condVal.error());
                    bool cond = std::holds_alternative<bool>(*condVal) ? std::get<bool>(*condVal) : false;

                    size_t jifIdx = anim_.instructions.size();
                    Instruction jif;
                    jif.op = Opcode::JUMP_IF_FALSE;
                    jif.fromValue = Value{cond};
                    anim_.instructions.push_back(jif);

                    auto r1 = CompileStmts(node.thenBody);
                    if (!r1) return r1;

                    if (!node.elseBody.empty()) {
                        size_t jmpIdx = anim_.instructions.size();
                        Instruction jmp;
                        jmp.op = Opcode::JUMP;
                        anim_.instructions.push_back(jmp);

                        anim_.instructions[jifIdx].auxIndex = static_cast<uint32_t>(anim_.instructions.size());
                        auto r2 = CompileStmts(node.elseBody);
                        if (!r2) return r2;
                        anim_.instructions[jmpIdx].auxIndex = static_cast<uint32_t>(anim_.instructions.size());
                    } else {
                        anim_.instructions[jifIdx].auxIndex = static_cast<uint32_t>(anim_.instructions.size());
                    }
                    return {};
                }
            }, stmt->node);
            if (!res) return res;
        }
        return {};
    }
};

} // namespace

Result<std::vector<CompiledAnim>> CompilePas(const PasProgram& program, const Schema& schema) {
    std::vector<CompiledAnim> result;
    result.reserve(program.anims.size());
    for (const auto& animDecl : program.anims) {
        AnimCompiler compiler(program.meta.fps, schema);
        auto compiled = compiler.Compile(animDecl);
        if (!compiled) return std::unexpected(compiled.error());
        result.push_back(std::move(*compiled));
    }
    return result;
}

} // namespace prism::anim

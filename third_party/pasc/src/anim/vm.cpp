#include "prism/anim/vm.hpp"
#include <algorithm>
#include <cmath>

namespace prism::anim {

namespace {

double ApplyEasing(EasingId easing, double t) {
    t = std::clamp(t, 0.0, 1.0);
    switch (easing) {
        case EasingId::Linear: return t;
        case EasingId::EaseInOutSine:
            return -(std::cos(3.14159265358979323846 * t) - 1.0) * 0.5;
        case EasingId::EaseOutQuad:
            return 1.0 - (1.0 - t) * (1.0 - t);
        case EasingId::EaseOutCubic:
            return 1.0 - std::pow(1.0 - t, 3.0);
    }
    return t;
}

Value InterpolateValue(const Value& a, const Value& b, double t) {
    float ft = static_cast<float>(t);
    if (std::holds_alternative<double>(a) && std::holds_alternative<double>(b)) {
        double da = std::get<double>(a);
        double db = std::get<double>(b);
        return Value{da + (db - da) * t};
    }
    if (std::holds_alternative<int64_t>(a) && std::holds_alternative<int64_t>(b)) {
        double da = static_cast<double>(std::get<int64_t>(a));
        double db = static_cast<double>(std::get<int64_t>(b));
        return Value{da + (db - da) * t};
    }
    if (std::holds_alternative<Vec2>(a) && std::holds_alternative<Vec2>(b)) {
        const auto& va = std::get<Vec2>(a);
        const auto& vb = std::get<Vec2>(b);
        return Value{Vec2{va.x + (vb.x - va.x) * ft, va.y + (vb.y - va.y) * ft}};
    }
    if (std::holds_alternative<Vec3>(a) && std::holds_alternative<Vec3>(b)) {
        const auto& va = std::get<Vec3>(a);
        const auto& vb = std::get<Vec3>(b);
        return Value{Vec3{va.x + (vb.x - va.x) * ft,
                          va.y + (vb.y - va.y) * ft,
                          va.z + (vb.z - va.z) * ft}};
    }
    if (std::holds_alternative<Quat>(a) && std::holds_alternative<Quat>(b)) {
        const auto& qa = std::get<Quat>(a);
        const auto& qb = std::get<Quat>(b);
        // Normalized linear interpolation (nlerp)
        Quat q{
            qa.x + (qb.x - qa.x) * ft,
            qa.y + (qb.y - qa.y) * ft,
            qa.z + (qb.z - qa.z) * ft,
            qa.w + (qb.w - qa.w) * ft,
        };
        float len = std::sqrt(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
        if (len > 1e-6f) {
            q.x /= len; q.y /= len; q.z /= len; q.w /= len;
        }
        return Value{q};
    }
    return t >= 1.0 ? b : a;
}

} // namespace

AnimVm::AnimVm(CompiledAnim anim, IWorldBridge& bridge, std::vector<ObjectHandle> initialParams)
    : anim_(std::move(anim)), bridge_(bridge), locals_(std::move(initialParams)) {
    if (locals_.size() < 32) locals_.resize(32, kInvalidObject);
    fibers_.push_back(Fiber{0, 0.0, 0, false});
}

void AnimVm::Update(double dt) {
    if (IsFinished()) return;
    double fixedDt = 1.0 / static_cast<double>(anim_.fps > 0 ? anim_.fps : 60);
    accumulator_ += dt;
    while (accumulator_ + 1e-9 >= fixedDt) {
        StepFixed(fixedDt);
        accumulator_ -= fixedDt;
        if (IsFinished()) break;
    }
}

bool AnimVm::IsFinished() const noexcept {
    if (!tweens_.empty()) return false;
    for (const auto& f : fibers_) {
        if (!f.finished) return false;
    }
    return true;
}

void AnimVm::StepFixed(double fixedDt) {
    // Snapshot count so newly spawned fibers start on this or next tick cleanly
    size_t count = fibers_.size();
    for (size_t i = 0; i < count; ++i) {
        auto& f = fibers_[i];
        if (f.finished) continue;
        if (f.waitFrames > 0) {
            --f.waitFrames;
            if (f.waitFrames > 0) continue;
        }
        if (f.waitTimer > 0.0) {
            f.waitTimer -= fixedDt;
            if (f.waitTimer > 1e-9) continue;
            f.waitTimer = 0.0;
        }
        ExecuteFiber(f);
    }

    UpdateTweens(fixedDt);
}

void AnimVm::UpdateTweens(double fixedDt) {
    for (size_t i = 0; i < tweens_.size();) {
        auto& tw = tweens_[i];
        tw.elapsed += fixedDt;
        double rawT = tw.duration > 0.0 ? std::min(tw.elapsed / tw.duration, 1.0) : 1.0;
        double easedT = ApplyEasing(tw.easing, rawT);
        Value v = InterpolateValue(tw.from, tw.to, easedT);
        if (tw.isBone) {
            bridge_.SetBoneTransform(tw.handle, tw.boneName, tw.prop, v);
        } else {
            bridge_.SetProperty(tw.handle, tw.prop, v);
        }
        if (rawT >= 1.0) {
            tweens_.erase(tweens_.begin() + static_cast<ptrdiff_t>(i));
        } else {
            ++i;
        }
    }
}

void AnimVm::ExecuteFiber(Fiber& fiber) {
    while (fiber.pc < anim_.instructions.size() && !fiber.finished) {
        const auto& instr = anim_.instructions[fiber.pc++];
        switch (instr.op) {
            case Opcode::OBJ_GET: {
                if (instr.slot >= locals_.size()) locals_.resize(instr.slot + 1, kInvalidObject);
                locals_[instr.slot] = bridge_.GetObject(anim_.stringTable[instr.strIndex]);
                break;
            }
            case Opcode::OBJ_CREATE: {
                if (instr.slot >= locals_.size()) locals_.resize(instr.slot + 1, kInvalidObject);
                locals_[instr.slot] = bridge_.CreateObject(
                    static_cast<TypeId>(instr.propOrType),
                    anim_.stringTable[instr.strIndex]);
                break;
            }
            case Opcode::OBJ_DELETE: {
                if (instr.slot < locals_.size() && locals_[instr.slot] != kInvalidObject) {
                    bridge_.DeleteObject(locals_[instr.slot]);
                    locals_[instr.slot] = kInvalidObject;
                }
                break;
            }
            case Opcode::PROP_SET: {
                bridge_.SetProperty(locals_[instr.slot],
                                    static_cast<PropId>(instr.propOrType),
                                    instr.fromValue);
                break;
            }
            case Opcode::PROP_TWEEN: {
                tweens_.push_back(ActiveTween{
                    locals_[instr.slot], false, "",
                    static_cast<PropId>(instr.propOrType),
                    static_cast<EasingId>(instr.easing),
                    instr.fromValue, instr.toValue, 0.0,
                    static_cast<double>(instr.durationSec)
                });
                break;
            }
            case Opcode::BONE_SET: {
                bridge_.SetBoneTransform(locals_[instr.slot],
                                         anim_.stringTable[instr.strIndex],
                                         static_cast<PropId>(instr.propOrType),
                                         instr.fromValue);
                break;
            }
            case Opcode::BONE_TWEEN: {
                tweens_.push_back(ActiveTween{
                    locals_[instr.slot], true, anim_.stringTable[instr.strIndex],
                    static_cast<PropId>(instr.propOrType),
                    static_cast<EasingId>(instr.easing),
                    instr.fromValue, instr.toValue, 0.0,
                    static_cast<double>(instr.durationSec)
                });
                break;
            }
            case Opcode::WAIT_TIME: {
                fiber.waitTimer = static_cast<double>(instr.durationSec);
                return;
            }
            case Opcode::WAIT_FRAMES: {
                fiber.waitFrames = instr.auxIndex;
                return;
            }
            case Opcode::SPAWN_FIBER: {
                Fiber child;
                child.pc = fiber.pc;
                fibers_.push_back(child);
                fiber.pc = instr.auxIndex;
                break;
            }
            case Opcode::YIELD: {
                return;
            }
            case Opcode::END_FIBER: {
                fiber.finished = true;
                return;
            }
            case Opcode::JUMP: {
                fiber.pc = instr.auxIndex;
                break;
            }
            case Opcode::JUMP_IF_FALSE: {
                bool cond = std::holds_alternative<bool>(instr.fromValue) && std::get<bool>(instr.fromValue);
                if (!cond) fiber.pc = instr.auxIndex;
                break;
            }
        }
    }
    fiber.finished = true;
}

} // namespace prism::anim

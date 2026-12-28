#pragma once

#include "prism/anim/bytecode.hpp"
#include "prism/anim/world_bridge.hpp"
#include <cstdint>
#include <vector>

namespace prism::anim {

/// Cooperative fiber VM runtime with deterministic fixed-step accumulator and tween manager.
class AnimVm {
public:
    AnimVm(CompiledAnim anim, IWorldBridge& bridge, std::vector<ObjectHandle> initialParams = {});

    /// Advances the animation timeline by `dt` seconds.
    /// Uses a deterministic fixed-step accumulator based on `anim.fps`.
    void Update(double dt);

    /// Returns true when all fibers and active tweens have completed.
    bool IsFinished() const noexcept;

private:
    struct Fiber {
        size_t pc = 0;
        double waitTimer = 0.0;
        uint32_t waitFrames = 0;
        bool finished = false;
    };

    struct ActiveTween {
        ObjectHandle handle = kInvalidObject;
        bool isBone = false;
        std::string boneName;
        PropId prop = PropId::Unknown;
        EasingId easing = EasingId::Linear;
        Value from;
        Value to;
        double elapsed = 0.0;
        double duration = 0.0;
    };

    void StepFixed(double fixedDt);
    void ExecuteFiber(Fiber& fiber);
    void UpdateTweens(double fixedDt);

    CompiledAnim anim_;
    IWorldBridge& bridge_;
    std::vector<ObjectHandle> locals_;
    std::vector<Fiber> fibers_;
    std::vector<ActiveTween> tweens_;
    double accumulator_ = 0.0;
};

} // namespace prism::anim

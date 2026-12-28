#pragma once

#include "prism/anim/schema.hpp"
#include <cstdint>
#include <string>
#include <vector>

namespace prism::anim {

enum class Opcode : uint8_t {
    OBJ_GET = 1,
    OBJ_CREATE = 2,
    OBJ_DELETE = 3,
    PROP_SET = 4,
    PROP_TWEEN = 5,
    BONE_SET = 6,
    BONE_TWEEN = 7,
    WAIT_TIME = 8,
    WAIT_FRAMES = 9,
    SPAWN_FIBER = 10,
    YIELD = 11,
    END_FIBER = 12,
    JUMP = 13,
    JUMP_IF_FALSE = 14,
};

struct Instruction {
    Opcode op = Opcode::END_FIBER;
    uint8_t flags = 0;
    uint16_t slot = 0;       // local variable slot
    uint16_t propOrType = 0; // PropId or TypeId
    uint16_t easing = 0;     // EasingId
    uint32_t strIndex = 0;   // string table index (object name, bone name, or string value)
    uint32_t auxIndex = 0;   // jump target, spawn length, or second string index
    float durationSec = 0.0f;
    Value fromValue;
    Value toValue;
};

struct CompiledAnim {
    std::string name;
    uint32_t fps = 60;
    std::vector<TypeId> paramTypes;
    std::vector<std::string> stringTable;
    std::vector<Instruction> instructions;
};

} // namespace prism::anim

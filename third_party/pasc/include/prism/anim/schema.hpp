#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace prism::anim {

/// Object type identifiers shared between compiler and runtime.
enum class TypeId : uint16_t {
    Unknown = 0,
    Node2D = 1,
    Node3D = 2,
    Sprite = 3,
    Camera = 4,
    Rig = 5,
    Light = 6,
};

/// Property identifiers shared between compiler and runtime.
enum class PropId : uint16_t {
    Unknown = 0,
    Position = 1,
    Rotation = 2,
    Scale = 3,
    Opacity = 4,
    Visible = 5,
    Texture = 6,
    Color = 7,
    Fov = 8,
    Intensity = 9,
};

/// Easing function identifiers shared between compiler and runtime.
enum class EasingId : uint16_t {
    Linear = 0,
    EaseInOutSine = 1,
    EaseOutQuad = 2,
    EaseOutCubic = 3,
};

/// Value type tags.
enum class ValueType : uint8_t {
    Null = 0,
    Bool = 1,
    Int = 2,
    Float = 3,
    Vec2 = 4,
    Vec3 = 5,
    Quat = 6,
    StringId = 7,
};

struct Vec2 {
    float x = 0.0f;
    float y = 0.0f;
    bool operator==(const Vec2&) const = default;
};

struct Vec3 {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    bool operator==(const Vec3&) const = default;
};

struct Quat {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    float w = 1.0f;
    bool operator==(const Quat&) const = default;
};

struct StringId {
    uint32_t index = 0;
    bool operator==(const StringId&) const = default;
};

using Value = std::variant<
    std::monostate,
    bool,
    int64_t,
    double,
    Vec2,
    Vec3,
    Quat,
    StringId
>;

inline ValueType GetValueType(const Value& v) noexcept {
    return static_cast<ValueType>(v.index());
}

struct PropertyDef {
    std::string name;
    PropId id;
    ValueType type;
};

struct TypeDef {
    std::string name;
    TypeId id;
    std::vector<PropertyDef> properties;
};

/// Single source of truth for object types, properties, and easings.
class Schema {
public:
    static const Schema& Default();

    std::optional<TypeId> FindType(std::string_view name) const;
    std::optional<PropertyDef> FindProperty(TypeId type, std::string_view propName) const;
    std::optional<EasingId> FindEasing(std::string_view name) const;

    const std::vector<TypeDef>& Types() const noexcept { return types_; }

private:
    std::vector<TypeDef> types_;
};

} // namespace prism::anim

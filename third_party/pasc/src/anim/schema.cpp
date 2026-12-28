#include "prism/anim/schema.hpp"

namespace prism::anim {

const Schema& Schema::Default() {
    static const Schema instance = [] {
        Schema s;
        s.types_ = {
            {"Node2D", TypeId::Node2D, {
                {"pos", PropId::Position, ValueType::Vec2},
                {"rot", PropId::Rotation, ValueType::Float},
                {"scale", PropId::Scale, ValueType::Vec2},
                {"visible", PropId::Visible, ValueType::Bool},
            }},
            {"Node3D", TypeId::Node3D, {
                {"pos", PropId::Position, ValueType::Vec3},
                {"rot", PropId::Rotation, ValueType::Quat},
                {"scale", PropId::Scale, ValueType::Vec3},
                {"visible", PropId::Visible, ValueType::Bool},
            }},
            {"Sprite", TypeId::Sprite, {
                {"pos", PropId::Position, ValueType::Vec2},
                {"rot", PropId::Rotation, ValueType::Float},
                {"scale", PropId::Scale, ValueType::Vec2},
                {"opacity", PropId::Opacity, ValueType::Float},
                {"visible", PropId::Visible, ValueType::Bool},
                {"texture", PropId::Texture, ValueType::StringId},
                {"color", PropId::Color, ValueType::Vec3},
            }},
            {"Camera", TypeId::Camera, {
                {"pos", PropId::Position, ValueType::Vec3},
                {"rot", PropId::Rotation, ValueType::Quat},
                {"fov", PropId::Fov, ValueType::Float},
                {"visible", PropId::Visible, ValueType::Bool},
            }},
            {"Rig", TypeId::Rig, {
                {"pos", PropId::Position, ValueType::Vec3},
                {"rot", PropId::Rotation, ValueType::Quat},
                {"scale", PropId::Scale, ValueType::Vec3},
                {"visible", PropId::Visible, ValueType::Bool},
            }},
            {"Light", TypeId::Light, {
                {"pos", PropId::Position, ValueType::Vec3},
                {"color", PropId::Color, ValueType::Vec3},
                {"intensity", PropId::Intensity, ValueType::Float},
                {"visible", PropId::Visible, ValueType::Bool},
            }},
        };
        return s;
    }();
    return instance;
}

std::optional<TypeId> Schema::FindType(std::string_view name) const {
    for (const auto& t : types_) {
        if (t.name == name) return t.id;
    }
    return std::nullopt;
}

std::optional<PropertyDef> Schema::FindProperty(TypeId type, std::string_view propName) const {
    for (const auto& t : types_) {
        if (t.id == type) {
            for (const auto& p : t.properties) {
                if (p.name == propName) return p;
            }
            return std::nullopt;
        }
    }
    return std::nullopt;
}

std::optional<EasingId> Schema::FindEasing(std::string_view name) const {
    if (name == "linear") return EasingId::Linear;
    if (name == "easeInOutSine") return EasingId::EaseInOutSine;
    if (name == "easeOutQuad") return EasingId::EaseOutQuad;
    if (name == "easeOutCubic") return EasingId::EaseOutCubic;
    return std::nullopt;
}

} // namespace prism::anim

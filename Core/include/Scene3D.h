#pragma once

#include "Graphics/Transform3D.h"
#include "prism/model/pmd.hpp"
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace prism::scene {

class Node3D : public std::enable_shared_from_this<Node3D> {
public:
    std::string name = "Node3D";
    prism::gfx::Vec3 position{0.0f, 0.0f, 0.0f};
    prism::gfx::Quat rotation{0.0f, 0.0f, 0.0f, 1.0f};
    prism::gfx::Vec3 scale{1.0f, 1.0f, 1.0f};
    bool visible = true;

    explicit Node3D(std::string nodeName = "Node3D") : name(std::move(nodeName)) {}
    virtual ~Node3D() = default;

    template <typename T, typename... Args>
    std::shared_ptr<T> AddChild(Args&&... args) {
        auto child = std::make_shared<T>(std::forward<Args>(args)...);
        child->parent_ = this;
        children_.push_back(child);
        return child;
    }

    const std::vector<std::shared_ptr<Node3D>>& Children() const noexcept { return children_; }

private:
    Node3D* parent_ = nullptr;
    std::vector<std::shared_ptr<Node3D>> children_;
};

class Camera3D : public Node3D {
public:
    float fovDegrees = 60.0f;
    float nearPlane = 0.1f;
    float farPlane = 1000.0f;

    explicit Camera3D(std::string nodeName = "Camera3D") : Node3D(std::move(nodeName)) {}

    prism::gfx::Mat4 GetProjectionMatrix(float aspect) const noexcept {
        return prism::gfx::Mat4::Perspective(fovDegrees * 3.14159265f / 180.0f, aspect, nearPlane, farPlane);
    }
};

class Light3D : public Node3D {
public:
    prism::gfx::Vec3 color{1.0f, 1.0f, 1.0f};
    float intensity = 1.0f;

    explicit Light3D(std::string nodeName = "Light3D") : Node3D(std::move(nodeName)) {}
};

class MeshNode3D : public Node3D {
public:
    std::shared_ptr<prism::model::Model> model;
    std::unordered_map<std::string, prism::gfx::Quat> boneRotations;
    std::unordered_map<std::string, prism::gfx::Vec3> bonePositions;

    explicit MeshNode3D(std::string nodeName = "MeshNode3D") : Node3D(std::move(nodeName)) {}
};

} // namespace prism::scene

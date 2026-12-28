#include "AnimBridge.h"

namespace prism::engine {

EngineWorldBridge::EngineWorldBridge(std::shared_ptr<Node> rootNode)
    : root_(std::move(rootNode)) {}

std::shared_ptr<Node> EngineWorldBridge::FindNodeByName(
    const std::shared_ptr<Node>& current, std::string_view name) const {
    if (!current) return nullptr;
    if (current->name == name) return current;
    return nullptr;
}

prism::anim::ObjectHandle EngineWorldBridge::RegisterNode(std::shared_ptr<Node> node) {
    prism::anim::ObjectHandle h = nextHandle_++;
    handleMap_[h] = std::move(node);
    return h;
}

prism::anim::ObjectHandle EngineWorldBridge::GetObject(std::string_view name) {
    auto node = FindNodeByName(root_, name);
    if (!node) return prism::anim::kInvalidObject;
    return RegisterNode(std::move(node));
}

prism::anim::ObjectHandle EngineWorldBridge::CreateObject(
    prism::anim::TypeId /*type*/, std::string_view name) {
    if (!root_) return prism::anim::kInvalidObject;
    auto node = root_->AddChild<Node>(std::string(name));
    return RegisterNode(std::move(node));
}

void EngineWorldBridge::DeleteObject(prism::anim::ObjectHandle handle) {
    auto it = handleMap_.find(handle);
    if (it == handleMap_.end()) return;
    if (root_ && it->second != root_) {
        root_->RemoveChild(it->second);
    }
    handleMap_.erase(it);
}

void EngineWorldBridge::SetProperty(prism::anim::ObjectHandle handle,
                                    prism::anim::PropId prop,
                                    const prism::anim::Value& value) {
    auto it = handleMap_.find(handle);
    if (it == handleMap_.end() || !it->second) return;
    auto& node = *it->second;

    switch (prop) {
        case prism::anim::PropId::Position:
            if (auto* v2 = std::get_if<prism::anim::Vec2>(&value)) {
                node.position = Vec2{v2->x, v2->y};
            } else if (auto* v3 = std::get_if<prism::anim::Vec3>(&value)) {
                node.position = Vec2{v3->x, v3->y};
            }
            break;
        case prism::anim::PropId::Scale:
            if (auto* v2 = std::get_if<prism::anim::Vec2>(&value)) {
                node.scale = Vec2{v2->x, v2->y};
            } else if (auto* v3 = std::get_if<prism::anim::Vec3>(&value)) {
                node.scale = Vec2{v3->x, v3->y};
            }
            break;
        case prism::anim::PropId::Visible:
            if (auto* b = std::get_if<bool>(&value)) {
                node.visible = *b;
            }
            break;
        default:
            break;
    }
}

void EngineWorldBridge::SetBoneTransform(prism::anim::ObjectHandle rigHandle,
                                         std::string_view boneName,
                                         prism::anim::PropId prop,
                                         const prism::anim::Value& value) {
    auto it = handleMap_.find(rigHandle);
    if (it == handleMap_.end() || !it->second) return;
    // 3D Rig bone transforms can be routed to MeshNode3D::boneRotations / bonePositions
    (void)boneName;
    (void)prop;
    (void)value;
}

} // namespace prism::engine

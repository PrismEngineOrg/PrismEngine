#pragma once

#include "prism/anim/world_bridge.hpp"
#include "prism/anim/vm.hpp"
#include "Scene.h"
#include "Scene3D.h"
#include <memory>
#include <string>
#include <unordered_map>

namespace prism::engine {

/// Bridges `prism::anim::AnimVm` to `PrismEngine`'s scene `Node` graph.
class EngineWorldBridge : public prism::anim::IWorldBridge {
public:
    explicit EngineWorldBridge(std::shared_ptr<Node> rootNode);

    prism::anim::ObjectHandle GetObject(std::string_view name) override;
    prism::anim::ObjectHandle CreateObject(prism::anim::TypeId type, std::string_view name) override;
    void DeleteObject(prism::anim::ObjectHandle handle) override;
    void SetProperty(prism::anim::ObjectHandle handle,
                     prism::anim::PropId prop,
                     const prism::anim::Value& value) override;
    void SetBoneTransform(prism::anim::ObjectHandle rigHandle,
                          std::string_view boneName,
                          prism::anim::PropId prop,
                          const prism::anim::Value& value) override;

private:
    std::shared_ptr<Node> FindNodeByName(const std::shared_ptr<Node>& current, std::string_view name) const;
    prism::anim::ObjectHandle RegisterNode(std::shared_ptr<Node> node);

    std::shared_ptr<Node> root_;
    prism::anim::ObjectHandle nextHandle_ = 1;
    std::unordered_map<prism::anim::ObjectHandle, std::shared_ptr<Node>> handleMap_;
};

/// Manages active `prism::anim::AnimVm` instances bound to a scene root.
class AnimRunner {
public:
    explicit AnimRunner(std::shared_ptr<Node> rootNode)
        : bridge_(std::move(rootNode)) {}

    void Play(prism::anim::CompiledAnim anim,
              std::vector<prism::anim::ObjectHandle> params = {}) {
        vms_.push_back(std::make_unique<prism::anim::AnimVm>(
            std::move(anim), bridge_, std::move(params)));
    }

    void Update(double dt) {
        for (size_t i = 0; i < vms_.size();) {
            vms_[i]->Update(dt);
            if (vms_[i]->IsFinished()) {
                vms_.erase(vms_.begin() + static_cast<ptrdiff_t>(i));
            } else {
                ++i;
            }
        }
    }

    size_t ActiveCount() const noexcept { return vms_.size(); }

private:
    EngineWorldBridge bridge_;
    std::vector<std::unique_ptr<prism::anim::AnimVm>> vms_;
};

} // namespace prism::engine

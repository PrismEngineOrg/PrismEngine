#pragma once
#include "Scene.h"
#include <memory>
#include <vector>

class Engine;

class Scene : public Node {
public:
    explicit Scene(std::string sceneName = "Scene") : Node(std::move(sceneName)) {}
    ~Scene() override = default;

    template <typename T, typename... Args>
    static std::shared_ptr<T> Create(Args&&... args) {
        return std::make_shared<T>(std::forward<Args>(args)...);
    }

    virtual void OnEnter() {}
    virtual void OnExit() {}
};

class Director {
public:
    static Director* GetInstance();

    void AttachEngine(Engine* engine) { m_Engine = engine; }
    Engine* GetEngine() const { return m_Engine; }

    void RunWithScene(const std::shared_ptr<Scene>& scene);
    void StartWithScene(const std::shared_ptr<Scene>& scene);
    void UpdateFrame(Engine& engine, float dt);
    void ReplaceScene(const std::shared_ptr<Scene>& scene);
    void PushScene(const std::shared_ptr<Scene>& scene);
    void PopScene();

    std::shared_ptr<Scene> GetRunningScene() const {
        return m_SceneStack.empty() ? nullptr : m_SceneStack.back();
    }

    Vec2 GetWinSize() const;
    void End();

private:
    Director() = default;

    void ApplyPendingSceneChange();

    Engine* m_Engine = nullptr;
    std::vector<std::shared_ptr<Scene>> m_SceneStack;
    std::shared_ptr<Scene> m_NextScene;
    bool m_ReplacePending = false;
    bool m_PopPending = false;
};

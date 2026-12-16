#include "Director.h"
#include "Engine.h"

Director* Director::GetInstance() {
    static Director instance;
    return &instance;
}

Vec2 Director::GetWinSize() const {
    if (!m_Engine) return { 0.0f, 0.0f };
    const auto& cfg = m_Engine->GetConfig();
    return { static_cast<float>(cfg.width), static_cast<float>(cfg.height) };
}

void Director::RunWithScene(const std::shared_ptr<Scene>& scene) {
    if (!m_Engine || !scene) return;

    StartWithScene(scene);
    m_Engine->Run([this](Engine& engine, float dt) { UpdateFrame(engine, dt); });
}

void Director::StartWithScene(const std::shared_ptr<Scene>& scene) {
    if (!m_Engine || !scene) return;

    m_SceneStack.clear();
    m_SceneStack.push_back(scene);
    scene->OnEnter();

    m_Engine->SetOnRender([this](Renderer2D& renderer) {
        if (auto current = GetRunningScene()) {
            current->RenderTree(renderer);
        }
    });

}

void Director::UpdateFrame(Engine& engine, float dt) {
    ApplyPendingSceneChange();
    if (auto current = GetRunningScene()) current->UpdateTree(engine, dt);
}

void Director::ReplaceScene(const std::shared_ptr<Scene>& scene) {
    if (!scene) return;
    m_NextScene = scene;
    m_ReplacePending = true;
    m_PopPending = false;
}

void Director::PushScene(const std::shared_ptr<Scene>& scene) {
    if (!scene) return;
    if (auto current = GetRunningScene()) {
        current->OnExit();
    }
    m_SceneStack.push_back(scene);
    scene->OnEnter();
}

void Director::PopScene() {
    if (m_SceneStack.size() <= 1) return;
    m_PopPending = true;
}

void Director::ApplyPendingSceneChange() {
    if (m_PopPending) {
        m_PopPending = false;
        if (m_SceneStack.size() > 1) {
            m_SceneStack.back()->OnExit();
            m_SceneStack.pop_back();
            m_SceneStack.back()->OnEnter();
        }
    }
    if (m_ReplacePending && m_NextScene) {
        m_ReplacePending = false;
        if (!m_SceneStack.empty()) {
            m_SceneStack.back()->OnExit();
            m_SceneStack.pop_back();
        }
        m_SceneStack.push_back(m_NextScene);
        m_NextScene.reset();
        m_SceneStack.back()->OnEnter();
    }
}

void Director::End() {
    if (m_Engine) {
        m_Engine->Shutdown();
    }
}

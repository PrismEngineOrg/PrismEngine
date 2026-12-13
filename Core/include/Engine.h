#pragma once
#include "Platform.h"
#include "Input.h"
#include "Audio.h"
#include "Graphics.h"
#include "Scene.h"
#include "Director.h"
#include <functional>
#include <memory>

struct EngineConfig {
    const char* title = "PrismEngine";
    int width = 800;
    int height = 600;
    int targetFPS = 60;
    bool fixedTimestep = true;
    Color clearColor = { 22, 25, 34, 255 };
};

class Engine {
public:
    bool Init(const EngineConfig& config);
    bool Initialize(const char* title, int width, int height) {
        EngineConfig config;
        config.title = title;
        config.width = width;
        config.height = height;
        if (Init(config)) {
            OnInit();
            return true;
        }
        return false;
    }

    virtual void OnInit() {}
    virtual void OnUpdate(float dt) { OnUpdate(*this, dt); }
    virtual void OnUpdate(Engine& /*engine*/, float /*dt*/) {}
    virtual void OnRender() {}

    void Run(const std::function<void(Engine&, float dt)>& onUpdate = nullptr);
    void SetOnRender(const std::function<void(Renderer2D&)>& onRender) { m_OnRender = onRender; }
    void Shutdown();

    InputSystem& GetInput() { return m_Input; }
    AudioSystem& GetAudio() { return m_Audio; }
    Renderer2D& GetRenderer() { return m_Renderer; }
    Node& GetRootNode() { return *m_RootNode; }
    const EngineConfig& GetConfig() const { return m_Config; }

    bool IsKeyDown(RawKey key) const {
        return m_Platform ? m_Platform->IsRawKeyDown(key) : false;
    }

    void PlayAudio(const SoundClip* clip, float volume = 1.0f, float pitch = 1.0f, bool loop = false) {
        m_Audio.Play(clip, volume, pitch, loop);
    }

private:
    IPlatform* m_Platform = nullptr;
    EngineConfig m_Config{};
    InputSystem m_Input{};
    AudioSystem m_Audio{};
    Renderer2D m_Renderer{};
    std::shared_ptr<Node> m_RootNode;
    std::function<void(Renderer2D&)> m_OnRender;
};
#include "Engine.h"
#include "Director.h"
#include "Log.h"
#include <chrono>
#include <thread>

bool Engine::Init(const EngineConfig& config) {
    m_Config = config;
    if (!m_HAL.Init(config.title, config.width, config.height)) {
        return false;
    }

    m_Renderer.Init(m_HAL.GetPlatform());
    m_RootNode = std::make_shared<Node>("Root");
    Director::GetInstance()->AttachEngine(this);

#if PRISM_ENABLE_AUDIO
    m_HAL.InitAudio(44100, [this](int16_t* outSamples, int frameCount) {
        m_Audio.MixStereo(outSamples, frameCount);
    });
#endif

    OnInit();
    return true;
}

void Engine::Run(const std::function<void(Engine&, float dt)>& onUpdate) {
    Director::GetInstance()->AttachEngine(this);
    PRISM_SYS_LOG("[Engine] Run() started (runningScene=%s)",
        Director::GetInstance()->GetRunningScene() ? "yes" : "none");
    using clock = std::chrono::steady_clock;
    auto lastTime = clock::now();

    while (m_HAL.PollEvents()) {
        auto frameStart = clock::now();
        float elapsed = std::chrono::duration<float>(frameStart - lastTime).count();
        lastTime = frameStart;
        if (elapsed > 0.1f) elapsed = 0.1f;

        float dt = (m_Config.fixedTimestep && m_Config.targetFPS > 0)
            ? (1.0f / static_cast<float>(m_Config.targetFPS))
            : elapsed;

        RunFrame(dt, onUpdate);

        if (m_Config.targetFPS > 0) {
            auto targetDuration = std::chrono::duration<double>(1.0 / m_Config.targetFPS);
            auto workTime = clock::now() - frameStart;
            if (workTime < targetDuration) {
                std::this_thread::sleep_for(targetDuration - workTime);
            }
        }
    }
}

void Engine::RunFrame(float dt, const std::function<void(Engine&, float dt)>& onUpdate) {
    if (!m_HAL.GetPlatform() || !m_RootNode) return;
    m_Input.Update(*m_HAL.GetPlatform());
    if (onUpdate) onUpdate(*this, dt);
    OnUpdate(dt);
    m_RootNode->UpdateTree(*this, dt);
    m_HAL.BeginFrame(m_Config.clearColor);
    m_RootNode->RenderTree(m_Renderer);
    if (m_OnRender) m_OnRender(m_Renderer);
    OnRender();
    if (m_OnSecondaryRender && m_HAL.GetScreenInfo(ScreenId::Secondary).available) {
        m_Renderer.SetScreen(ScreenId::Secondary);
        m_OnSecondaryRender(m_Renderer);
        m_Renderer.SetScreen(ScreenId::Primary);
    }
    m_HAL.EndFrame();
}

void Engine::Shutdown() {
    m_RootNode.reset();
#if PRISM_ENABLE_AUDIO
    m_HAL.ShutdownAudio();
#endif
    m_Renderer.Shutdown();
    m_HAL.Shutdown();
}

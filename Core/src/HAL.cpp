#include "HAL.h"

bool HAL::Init(const char* title, int width, int height) {
    m_LogicalWidth = width;
    m_LogicalHeight = height;
    m_Platform = CreatePlatform();
    if (!m_Platform) return false;
    if (!m_Platform->Init(title, width, height)) {
        delete m_Platform;
        m_Platform = nullptr;
        return false;
    }
    return true;
}

void HAL::Shutdown() {
    if (m_Platform) {
        m_Platform->Shutdown();
        delete m_Platform;
        m_Platform = nullptr;
    }
}

bool HAL::PollEvents() {
    return m_Platform ? m_Platform->PollEvents() : false;
}

bool HAL::IsRawKeyDown(RawKey key) const {
    return m_Platform ? m_Platform->IsRawKeyDown(key) : false;
}

RawPointerState HAL::GetRawPointer() const {
    return m_Platform ? m_Platform->GetRawPointer() : RawPointerState{};
}

TouchscreenState HAL::GetTouchscreenState() const {
    return m_Platform ? m_Platform->GetTouchscreenState() : TouchscreenState{};
}

bool HAL::HasTouchscreen() const {
    return m_Platform && m_Platform->HasTouchscreen();
}

AnalogStickState HAL::GetCirclePadState() const {
    return m_Platform ? m_Platform->GetCirclePadState() : AnalogStickState{};
}

AnalogStickState HAL::GetCStickState() const {
    return m_Platform ? m_Platform->GetCStickState() : AnalogStickState{};
}

ScreenInfo HAL::GetScreenInfo(ScreenId screen) const {
    return m_Platform ? m_Platform->GetScreenInfo(screen) : ScreenInfo{};
}

void HAL::SelectScreen(ScreenId screen) {
    if (m_Platform) m_Platform->SelectScreen(screen);
}

TextureHandle HAL::CreateTexture(int width, int height, const uint8_t* rgbaPixels) {
    return m_Platform ? m_Platform->CreateTexture(width, height, rgbaPixels) : INVALID_TEXTURE;
}

TextureHandle HAL::CreateTextureFromFile(const char* path) {
    return m_Platform ? m_Platform->CreateTextureFromFile(path) : INVALID_TEXTURE;
}

void HAL::GetTextureSize(TextureHandle handle, int& width, int& height) {
    if (m_Platform) {
        m_Platform->GetTextureSize(handle, width, height);
    } else {
        width = 0;
        height = 0;
    }
}

void HAL::DestroyTexture(TextureHandle handle) {
    if (m_Platform) m_Platform->DestroyTexture(handle);
}

void HAL::BeginFrame(Color clearColor) {
    if (m_Platform) m_Platform->BeginFrame(clearColor);
}

void HAL::DrawQuad(TextureHandle texture,
                   float srcX, float srcY, float srcW, float srcH,
                   float dstX, float dstY, float dstW, float dstH,
                   Color tint) {
    if (m_Platform) {
        m_Platform->DrawQuad(texture, srcX, srcY, srcW, srcH, dstX, dstY, dstW, dstH, tint);
    }
}

void HAL::EndFrame() {
    if (m_Platform) m_Platform->EndFrame();
}

#if PRISM_ENABLE_SHADERS
ShaderHandle HAL::CreateShader(const ShaderDesc& desc) {
    return m_Platform ? m_Platform->CreateShader(desc) : INVALID_SHADER;
}

void HAL::DestroyShader(ShaderHandle handle) {
    if (m_Platform && handle != INVALID_SHADER) m_Platform->DestroyShader(handle);
}

void HAL::BindShader(ShaderHandle handle) {
    if (m_Platform) m_Platform->BindShader(handle);
}

void HAL::SetShaderUniformFloat(ShaderHandle handle, const char* name, float value) {
    if (m_Platform && handle != INVALID_SHADER) m_Platform->SetShaderUniformFloat(handle, name, value);
}

void HAL::SetShaderUniformVec4(ShaderHandle handle, const char* name, float x, float y, float z, float w) {
    if (m_Platform && handle != INVALID_SHADER) m_Platform->SetShaderUniformVec4(handle, name, x, y, z, w);
}
#endif

#if PRISM_ENABLE_AUDIO
bool HAL::InitAudio(int sampleRate, AudioRenderCallback callback) {
    return m_Platform ? m_Platform->InitAudio(sampleRate, std::move(callback)) : false;
}

void HAL::ShutdownAudio() {
    if (m_Platform) m_Platform->ShutdownAudio();
}
#endif

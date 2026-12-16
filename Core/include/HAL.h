#pragma once
#include "Platform.h"

class HAL {
public:
    HAL() = default;
    ~HAL() = default;

    bool Init(const char* title, int width, int height);
    void Shutdown();

    bool PollEvents();
    bool IsRawKeyDown(RawKey key) const;
    RawPointerState GetRawPointer() const;
    TouchscreenState GetTouchscreenState() const;
    bool HasTouchscreen() const;
    AnalogStickState GetCirclePadState() const;
    AnalogStickState GetCStickState() const;
    ScreenInfo GetScreenInfo(ScreenId screen) const;
    void SelectScreen(ScreenId screen);

    TextureHandle CreateTexture(int width, int height, const uint8_t* rgbaPixels);
    TextureHandle CreateTextureFromFile(const char* path);
    void GetTextureSize(TextureHandle handle, int& width, int& height);
    void DestroyTexture(TextureHandle handle);

    void BeginFrame(Color clearColor);
    void DrawQuad(TextureHandle texture,
                  float srcX, float srcY, float srcW, float srcH,
                  float dstX, float dstY, float dstW, float dstH,
                  Color tint);
    void EndFrame();

#if PRISM_ENABLE_SHADERS
    ShaderHandle CreateShader(const ShaderDesc& desc);
    void DestroyShader(ShaderHandle handle);
    void BindShader(ShaderHandle handle);
    void SetShaderUniformFloat(ShaderHandle handle, const char* name, float value);
    void SetShaderUniformVec4(ShaderHandle handle, const char* name, float x, float y, float z, float w);
#endif

#if PRISM_ENABLE_AUDIO
    bool InitAudio(int sampleRate, AudioRenderCallback callback);
    void ShutdownAudio();
#endif

    IPlatform* GetPlatform() const { return m_Platform; }
    int GetLogicalWidth() const { return m_LogicalWidth; }
    int GetLogicalHeight() const { return m_LogicalHeight; }

private:
    IPlatform* m_Platform = nullptr;
    int m_LogicalWidth = 640;
    int m_LogicalHeight = 480;
};

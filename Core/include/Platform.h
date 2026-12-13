#pragma once
#include <cstdint>
#include <functional>
#include <string>

using TextureHandle = uint32_t;
constexpr TextureHandle INVALID_TEXTURE = 0;

struct Color {
    uint8_t r = 255, g = 255, b = 255, a = 255;
};

enum class RawKey : uint16_t {
    Unknown = 0,
    W, A, S, D,
    Up, Down, Left, Right,
    Space, Enter, Escape, Shift,
    Z, X, C, R,
    GamepadA, GamepadB, GamepadX, GamepadY,
    GamepadUp, GamepadDown, GamepadLeft, GamepadRight,
    GamepadStart,
    GamepadL, GamepadR, GamepadZL, GamepadZR,
    GamepadSelect, GamepadHome, GamepadPlus, GamepadMinus,
    Count
};

struct RawPointerState {
    float x = 0.0f;
    float y = 0.0f;
    bool primaryDown = false;
    bool secondaryDown = false;
};

using AudioRenderCallback = std::function<void(int16_t* outSamples, int frameCount)>;

using ShaderHandle = uint32_t;
constexpr ShaderHandle INVALID_SHADER = 0;

struct ShaderDesc {
    const char* vertexSource = nullptr;
    const char* fragmentSource = nullptr;
    const char* name = nullptr;
};

class IPlatform {
public:
    virtual ~IPlatform() = default;

    virtual bool Init(const char* title, int width, int height) = 0;
    virtual void Shutdown() = 0;
    virtual bool PollEvents() = 0;

    virtual bool IsRawKeyDown(RawKey key) const = 0;
    virtual RawPointerState GetRawPointer() const = 0;

    virtual TextureHandle CreateTexture(int width, int height, const uint8_t* rgbaPixels) = 0;
    virtual TextureHandle CreateTextureFromFile(const char* path) = 0;
    virtual void GetTextureSize(TextureHandle handle, int& width, int& height) = 0;
    virtual void DestroyTexture(TextureHandle handle) = 0;
    virtual void BeginFrame(Color clearColor) = 0;
    virtual void DrawQuad(TextureHandle texture,
                          float srcX, float srcY, float srcW, float srcH,
                          float dstX, float dstY, float dstW, float dstH,
                          Color tint) = 0;
    virtual void EndFrame() = 0;

    virtual ShaderHandle CreateShader(const ShaderDesc& /*desc*/) { return INVALID_SHADER; }
    virtual void DestroyShader(ShaderHandle /*handle*/) {}
    virtual void BindShader(ShaderHandle /*handle*/) {}
    virtual void SetShaderUniformFloat(ShaderHandle /*handle*/, const char* /*name*/, float /*value*/) {}
    virtual void SetShaderUniformVec4(ShaderHandle /*handle*/, const char* /*name*/, float /*x*/, float /*y*/, float /*z*/, float /*w*/) {}

    virtual bool InitAudio(int sampleRate, AudioRenderCallback callback) = 0;
    virtual void ShutdownAudio() = 0;
};

IPlatform* CreatePlatform();

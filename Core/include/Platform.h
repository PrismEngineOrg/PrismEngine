#pragma once
#include <cstdint>
#include <functional>
#include <string>

using TextureHandle = uint32_t;
constexpr TextureHandle INVALID_TEXTURE = 0;

struct Color {
    uint8_t r = 255, g = 255, b = 255, a = 255;
};

enum class InputMode : uint8_t {
    Keyboard = 0,
    Console = 1
};

enum class ScreenId : uint8_t { Primary = 0, Secondary = 1 };

struct ScreenInfo {
    int width = 0;
    int height = 0;
    bool available = false;
};

enum class RawKey : uint16_t {
    Unknown = 0,

    // Keyboard keys
    A, B, C, D, E, F, G, H, I, J, K, L, M,
    N, O, P, Q, R, S, T, U, V, W, X, Y, Z,
    Num0, Num1, Num2, Num3, Num4, Num5, Num6, Num7, Num8, Num9,
    F1, F2, F3, F4, F5, F6, F7, F8, F9, F10, F11, F12,
    Up, Down, Left, Right,
    Space, Enter, Escape, Tab, Backspace, Delete, Insert,
    Home, End, PageUp, PageDown,
    Shift, Ctrl, Alt, Super, CapsLock,
    Comma, Period, Slash, Semicolon, Quote,
    LBracket, RBracket, Backslash, Minus, Equals, Grave,

    // Console / Gamepad buttons
    GamepadA, GamepadB, GamepadX, GamepadY,
    GamepadUp, GamepadDown, GamepadLeft, GamepadRight,
    GamepadStart, GamepadSelect, GamepadHome, GamepadPlus, GamepadMinus,
    GamepadL, GamepadR, GamepadZL, GamepadZR,
    GamepadLStick, GamepadRStick,
    Gamepad1, Gamepad2, GamepadC, GamepadZ,

    Count
};

constexpr bool IsKeyboardKey(RawKey key) {
    return static_cast<uint16_t>(key) >= static_cast<uint16_t>(RawKey::A)
        && static_cast<uint16_t>(key) <= static_cast<uint16_t>(RawKey::Grave);
}

constexpr bool IsConsoleButton(RawKey key) {
    return static_cast<uint16_t>(key) >= static_cast<uint16_t>(RawKey::GamepadA)
        && static_cast<uint16_t>(key) < static_cast<uint16_t>(RawKey::Count);
}

struct RawPointerState {
    float x = 0.0f;
    float y = 0.0f;
    bool primaryDown = false;
    bool secondaryDown = false;
};

struct TouchscreenState {
    float x = 0.0f;
    float y = 0.0f;
    bool pressed = false;
};

struct AnalogStickState {
    float x = 0.0f;
    float y = 0.0f;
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
    virtual TouchscreenState GetTouchscreenState() const { return {}; }
    virtual bool HasTouchscreen() const { return false; }
    virtual AnalogStickState GetCirclePadState() const { return {}; }
    virtual AnalogStickState GetCStickState() const { return {}; }
    virtual ScreenInfo GetScreenInfo(ScreenId screen) const {
        return screen == ScreenId::Primary ? ScreenInfo{ 640, 480, true } : ScreenInfo{};
    }
    virtual void SelectScreen(ScreenId /*screen*/) {}

    virtual TextureHandle CreateTexture(int width, int height, const uint8_t* rgbaPixels) = 0;
    virtual TextureHandle CreateTextureFromFile(const char* path) = 0;
    virtual void GetTextureSize(TextureHandle handle, int& width, int& height) = 0;
    virtual void DestroyTexture(TextureHandle handle) = 0;
    virtual void BeginFrame(Color clearColor) = 0;
    virtual void DrawQuad(TextureHandle texture,
                          float srcX, float srcY, float srcW, float srcH,
                          float dstX, float dstY, float dstW, float dstH,
                          Color tint) = 0;
    virtual bool DrawPlatformText(const std::string& /*text*/, float /*x*/, float /*y*/,
                                  float /*scale*/, Color /*color*/) { return false; }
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

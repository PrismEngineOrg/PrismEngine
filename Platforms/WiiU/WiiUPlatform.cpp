#include "Platform.h"
#include <whb/proc.h>
#include <vpad/input.h>
#include <coreinit/screen.h>
#include <coreinit/cache.h>
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <unordered_map>
#include <vector>

class WiiUPlatform : public IPlatform {
public:
    static constexpr int TV_W = 1280;
    static constexpr int TV_H = 720;

    bool Init(const char* /*title*/, int width, int height) override {
        WHBProcInit();
        OSScreenInit();
        m_TvBufSize = OSScreenGetBufferSizeEx(SCREEN_TV);
        m_DrcBufSize = OSScreenGetBufferSizeEx(SCREEN_DRC);
        m_TvBuf = aligned_alloc(0x100, m_TvBufSize);
        m_DrcBuf = aligned_alloc(0x100, m_DrcBufSize);
        OSScreenSetBufferEx(SCREEN_TV, m_TvBuf);
        OSScreenSetBufferEx(SCREEN_DRC, m_DrcBuf);
        OSScreenEnableEx(SCREEN_TV, TRUE);
        OSScreenEnableEx(SCREEN_DRC, TRUE);

        m_LogicalWidth = (width > 0) ? static_cast<float>(width) : 640.0f;
        m_LogicalHeight = (height > 0) ? static_cast<float>(height) : 480.0f;
        m_Scale = std::min(static_cast<float>(TV_W) / m_LogicalWidth,
                           static_cast<float>(TV_H) / m_LogicalHeight);
        return true;
    }

    void Shutdown() override {
        ShutdownAudio();
        m_Textures.clear();
        if (m_TvBuf) { free(m_TvBuf); m_TvBuf = nullptr; }
        if (m_DrcBuf) { free(m_DrcBuf); m_DrcBuf = nullptr; }
        OSScreenShutdown();
        WHBProcShutdown();
    }

    bool PollEvents() override {
        VPADReadError err;
        VPADRead(VPAD_CHAN_0, &m_Vpad, 1, &err);
        return WHBProcIsRunning();
    }

    bool IsRawKeyDown(RawKey key) const override {
        uint32_t held = m_Vpad.hold;
        switch (key) {
            case RawKey::GamepadUp:
            case RawKey::Up:
            case RawKey::W:     return (held & VPAD_BUTTON_UP) || (m_Vpad.leftStick.y > 0.3f);
            case RawKey::GamepadDown:
            case RawKey::Down:
            case RawKey::S:     return (held & VPAD_BUTTON_DOWN) || (m_Vpad.leftStick.y < -0.3f);
            case RawKey::GamepadLeft:
            case RawKey::Left:
            case RawKey::A:     return (held & VPAD_BUTTON_LEFT) || (m_Vpad.leftStick.x < -0.3f);
            case RawKey::GamepadRight:
            case RawKey::Right:
            case RawKey::D:     return (held & VPAD_BUTTON_RIGHT) || (m_Vpad.leftStick.x > 0.3f);
            case RawKey::GamepadA:
            case RawKey::Space: return (held & VPAD_BUTTON_A) != 0;
            case RawKey::GamepadB:
            case RawKey::R:     return (held & VPAD_BUTTON_B) != 0;
            case RawKey::GamepadX: return (held & VPAD_BUTTON_X) != 0;
            case RawKey::GamepadY: return (held & VPAD_BUTTON_Y) != 0;
            case RawKey::GamepadStart:
            case RawKey::Enter: return (held & VPAD_BUTTON_PLUS) != 0;
            default:            return false;
        }
    }

    RawPointerState GetRawPointer() const override {
        RawPointerState ptr;
        ptr.primaryDown = m_Vpad.tpNormal.touched != 0;
        ptr.x = (static_cast<float>(m_Vpad.tpNormal.x) / 1280.0f) * m_LogicalWidth;
        ptr.y = (static_cast<float>(m_Vpad.tpNormal.y) / 720.0f) * m_LogicalHeight;
        return ptr;
    }

    TextureHandle CreateTexture(int width, int height, const uint8_t* rgbaPixels) override {
        WiiUTexture tex;
        tex.width = width;
        tex.height = height;
        tex.pixels.resize(static_cast<size_t>(width * height * 4));
        if (rgbaPixels) std::memcpy(tex.pixels.data(), rgbaPixels, tex.pixels.size());
        TextureHandle h = m_NextTex++;
        m_Textures[h] = std::move(tex);
        return h;
    }

    TextureHandle CreateTextureFromFile(const char* /*path*/) override { return INVALID_TEXTURE; }

    void GetTextureSize(TextureHandle handle, int& width, int& height) override {
        auto it = m_Textures.find(handle);
        if (it != m_Textures.end()) {
            width = it->second.width;
            height = it->second.height;
        } else {
            width = 0;
            height = 0;
        }
    }

    void DestroyTexture(TextureHandle handle) override { m_Textures.erase(handle); }

    void BeginFrame(Color clearColor) override {
        uint32_t c = (static_cast<uint32_t>(clearColor.r) << 24) |
                     (static_cast<uint32_t>(clearColor.g) << 16) |
                     (static_cast<uint32_t>(clearColor.b) << 8) |
                     static_cast<uint32_t>(clearColor.a);
        OSScreenClearBufferEx(SCREEN_TV, c);
        OSScreenClearBufferEx(SCREEN_DRC, c);
    }

    void DrawQuad(TextureHandle texture,
                  float srcX, float srcY, float srcW, float srcH,
                  float dstX, float dstY, float dstW, float dstH,
                  Color tint) override {
        auto it = m_Textures.find(texture);
        if (it == m_Textures.end()) return;
        const WiiUTexture& tex = it->second;

        int x0 = std::max(0, static_cast<int>(dstX * m_Scale));
        int y0 = std::max(0, static_cast<int>(dstY * m_Scale));
        int x1 = std::min(TV_W, static_cast<int>((dstX + dstW) * m_Scale));
        int y1 = std::min(TV_H, static_cast<int>((dstY + dstH) * m_Scale));

        for (int y = y0; y < y1; ++y) {
            float v = (dstH > 0.0f) ? (((y / m_Scale) - dstY) / dstH) : 0.0f;
            int sy = std::clamp(static_cast<int>(srcY + v * srcH), 0, tex.height - 1);
            for (int x = x0; x < x1; ++x) {
                float u = (dstW > 0.0f) ? (((x / m_Scale) - dstX) / dstW) : 0.0f;
                int sx = std::clamp(static_cast<int>(srcX + u * srcW), 0, tex.width - 1);
                const uint8_t* p = &tex.pixels[(sy * tex.width + sx) * 4];
                uint8_t a = static_cast<uint8_t>((p[3] * tint.a) / 255);
                if (a < 128) continue;
                uint32_t c = (static_cast<uint32_t>((p[0] * tint.r) / 255) << 24) |
                             (static_cast<uint32_t>((p[1] * tint.g) / 255) << 16) |
                             (static_cast<uint32_t>((p[2] * tint.b) / 255) << 8) | 0xFF;
                OSScreenPutPixelEx(SCREEN_TV, x, y, c);
            }
        }
    }

    void EndFrame() override {
        DCFlushRange(m_TvBuf, m_TvBufSize);
        DCFlushRange(m_DrcBuf, m_DrcBufSize);
        OSScreenFlipBuffersEx(SCREEN_TV);
        OSScreenFlipBuffersEx(SCREEN_DRC);
    }

    bool InitAudio(int /*sampleRate*/, AudioRenderCallback callback) override {
        m_AudioCallback = std::move(callback);
        return true;
    }

    void ShutdownAudio() override {}

private:
    struct WiiUTexture {
        int width = 0;
        int height = 0;
        std::vector<uint8_t> pixels;
    };

    void* m_TvBuf = nullptr;
    void* m_DrcBuf = nullptr;
    uint32_t m_TvBufSize = 0;
    uint32_t m_DrcBufSize = 0;
    VPADStatus m_Vpad{};
    float m_LogicalWidth = 640.0f;
    float m_LogicalHeight = 480.0f;
    float m_Scale = 1.0f;
    AudioRenderCallback m_AudioCallback;
    TextureHandle m_NextTex = 1;
    std::unordered_map<TextureHandle, WiiUTexture> m_Textures;
};

IPlatform* CreatePlatform() {
    return new WiiUPlatform();
}

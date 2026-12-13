#include "Platform.h"
#include <nds.h>
#include <algorithm>
#include <cstring>
#include <unordered_map>
#include <vector>

class NDSPlatform : public IPlatform {
public:
    static constexpr int SCREEN_W = 256;
    static constexpr int SCREEN_H = 192;

    bool Init(const char* /*title*/, int width, int height) override {
        videoSetMode(MODE_5_2D);
        vramSetBankA(VRAM_A_MAIN_BG);
        m_BgId = bgInit(3, BgType_Bmp16, BgSize_B16_256x256, 0, 0);
        m_BackBuffer = static_cast<u16*>(bgGetGfxPtr(m_BgId));

        m_LogicalWidth = (width > 0) ? static_cast<float>(width) : static_cast<float>(SCREEN_W);
        m_LogicalHeight = (height > 0) ? static_cast<float>(height) : static_cast<float>(SCREEN_H);
        m_ScaleX = static_cast<float>(SCREEN_W) / m_LogicalWidth;
        m_ScaleY = static_cast<float>(SCREEN_H) / m_LogicalHeight;
        return true;
    }

    void Shutdown() override {
        ShutdownAudio();
        m_Textures.clear();
    }

    bool PollEvents() override {
        scanKeys();
        touchRead(&m_Touch);
        return pmMainLoop();
    }

    bool IsRawKeyDown(RawKey key) const override {
        u32 held = keysHeld();
        switch (key) {
            case RawKey::GamepadUp:
            case RawKey::Up:
            case RawKey::W:     return (held & KEY_UP) != 0;
            case RawKey::GamepadDown:
            case RawKey::Down:
            case RawKey::S:     return (held & KEY_DOWN) != 0;
            case RawKey::GamepadLeft:
            case RawKey::Left:
            case RawKey::A:     return (held & KEY_LEFT) != 0;
            case RawKey::GamepadRight:
            case RawKey::Right:
            case RawKey::D:     return (held & KEY_RIGHT) != 0;
            case RawKey::GamepadA:
            case RawKey::Space: return (held & KEY_A) != 0;
            case RawKey::GamepadB:
            case RawKey::R:     return (held & KEY_B) != 0;
            case RawKey::GamepadX: return (held & KEY_X) != 0;
            case RawKey::GamepadY: return (held & KEY_Y) != 0;
            case RawKey::GamepadStart:
            case RawKey::Enter: return (held & KEY_START) != 0;
            default:            return false;
        }
    }

    RawPointerState GetRawPointer() const override {
        RawPointerState ptr;
        ptr.primaryDown = (keysHeld() & KEY_TOUCH) != 0;
        ptr.x = static_cast<float>(m_Touch.px) / m_ScaleX;
        ptr.y = static_cast<float>(m_Touch.py) / m_ScaleY;
        return ptr;
    }

    TextureHandle CreateTexture(int width, int height, const uint8_t* rgbaPixels) override {
        NDSTexture tex;
        tex.width = width;
        tex.height = height;
        tex.pixels.resize(static_cast<size_t>(width * height * 4));
        if (rgbaPixels) {
            std::memcpy(tex.pixels.data(), rgbaPixels, tex.pixels.size());
        }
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
        if (!m_BackBuffer) return;
        u16 c = RGB15(clearColor.r >> 3, clearColor.g >> 3, clearColor.b >> 3) | BIT(15);
        for (int y = 0; y < SCREEN_H; ++y) {
            for (int x = 0; x < SCREEN_W; ++x) {
                m_BackBuffer[y * 256 + x] = c;
            }
        }
    }

    void DrawQuad(TextureHandle texture,
                  float srcX, float srcY, float srcW, float srcH,
                  float dstX, float dstY, float dstW, float dstH,
                  Color tint) override {
        if (!m_BackBuffer) return;
        auto it = m_Textures.find(texture);
        if (it == m_Textures.end()) return;
        const NDSTexture& tex = it->second;

        int x0 = std::max(0, static_cast<int>(dstX * m_ScaleX));
        int y0 = std::max(0, static_cast<int>(dstY * m_ScaleY));
        int x1 = std::min(SCREEN_W, static_cast<int>((dstX + dstW) * m_ScaleX));
        int y1 = std::min(SCREEN_H, static_cast<int>((dstY + dstH) * m_ScaleY));

        for (int y = y0; y < y1; ++y) {
            float v = (dstH > 0.0f) ? (((y / m_ScaleY) - dstY) / dstH) : 0.0f;
            int sy = std::clamp(static_cast<int>(srcY + v * srcH), 0, tex.height - 1);
            for (int x = x0; x < x1; ++x) {
                float u = (dstW > 0.0f) ? (((x / m_ScaleX) - dstX) / dstW) : 0.0f;
                int sx = std::clamp(static_cast<int>(srcX + u * srcW), 0, tex.width - 1);
                const uint8_t* p = &tex.pixels[(sy * tex.width + sx) * 4];
                uint8_t a = static_cast<uint8_t>((p[3] * tint.a) / 255);
                if (a < 128) continue;
                uint8_t r = static_cast<uint8_t>((p[0] * tint.r) / 255);
                uint8_t g = static_cast<uint8_t>((p[1] * tint.g) / 255);
                uint8_t b = static_cast<uint8_t>((p[2] * tint.b) / 255);
                m_BackBuffer[y * 256 + x] = RGB15(r >> 3, g >> 3, b >> 3) | BIT(15);
            }
        }
    }

    void EndFrame() override {
        swiWaitForVBlank();
    }

    bool InitAudio(int /*sampleRate*/, AudioRenderCallback callback) override {
        soundEnable();
        m_AudioCallback = std::move(callback);
        m_AudioEnabled = true;
        return true;
    }

    void ShutdownAudio() override {
        if (m_AudioEnabled) {
            soundDisable();
            m_AudioEnabled = false;
        }
    }

private:
    struct NDSTexture {
        int width = 0;
        int height = 0;
        std::vector<uint8_t> pixels;
    };

    int m_BgId = 0;
    u16* m_BackBuffer = nullptr;
    touchPosition m_Touch{};
    float m_LogicalWidth = 256.0f;
    float m_LogicalHeight = 192.0f;
    float m_ScaleX = 1.0f;
    float m_ScaleY = 1.0f;

    bool m_AudioEnabled = false;
    AudioRenderCallback m_AudioCallback;

    TextureHandle m_NextTex = 1;
    std::unordered_map<TextureHandle, NDSTexture> m_Textures;
};

IPlatform* CreatePlatform() {
    return new NDSPlatform();
}

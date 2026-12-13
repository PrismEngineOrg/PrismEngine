#include "Platform.h"
#include <switch.h>
#include <algorithm>
#include <atomic>
#include <cstring>
#include <malloc.h>
#include <thread>
#include <unordered_map>
#include <vector>

class SwitchPlatform : public IPlatform {
public:
    static constexpr int FB_W = 1280;
    static constexpr int FB_H = 720;

    bool Init(const char* /*title*/, int width, int height) override {
        romfsInit();
        padConfigureInput(1, HidNpadStyleSet_NpadStandard);
        padInitializeDefault(&m_Pad);

        m_Window = nwindowGetDefault();
        framebufferCreate(&m_Fb, m_Window, FB_W, FB_H, PIXEL_FORMAT_RGBA_8888, 2);
        framebufferMakeLinear(&m_Fb);

        m_LogicalWidth = (width > 0) ? static_cast<float>(width) : 640.0f;
        m_LogicalHeight = (height > 0) ? static_cast<float>(height) : 480.0f;
        m_Scale = std::min(static_cast<float>(FB_W) / m_LogicalWidth,
                           static_cast<float>(FB_H) / m_LogicalHeight);
        m_OffsetX = (static_cast<float>(FB_W) - m_LogicalWidth * m_Scale) * 0.5f;
        m_OffsetY = (static_cast<float>(FB_H) - m_LogicalHeight * m_Scale) * 0.5f;
        return true;
    }

    void Shutdown() override {
        ShutdownAudio();
        m_Textures.clear();
        framebufferClose(&m_Fb);
        romfsExit();
    }

    bool PollEvents() override {
        padUpdate(&m_Pad);
        return appletMainLoop();
    }

    bool IsRawKeyDown(RawKey key) const override {
        u64 held = padGetButtons(&m_Pad);
        HidAnalogStickState stick = padGetStickPos(&m_Pad, 0);
        switch (key) {
            case RawKey::GamepadUp:
            case RawKey::Up:
            case RawKey::W:     return (held & HidNpadButton_Up) || (stick.y > 10000);
            case RawKey::GamepadDown:
            case RawKey::Down:
            case RawKey::S:     return (held & HidNpadButton_Down) || (stick.y < -10000);
            case RawKey::GamepadLeft:
            case RawKey::Left:
            case RawKey::A:     return (held & HidNpadButton_Left) || (stick.x < -10000);
            case RawKey::GamepadRight:
            case RawKey::Right:
            case RawKey::D:     return (held & HidNpadButton_Right) || (stick.x > 10000);
            case RawKey::GamepadA:
            case RawKey::Space: return (held & HidNpadButton_A) != 0;
            case RawKey::GamepadB:
            case RawKey::R:     return (held & HidNpadButton_B) != 0;
            case RawKey::GamepadX: return (held & HidNpadButton_X) != 0;
            case RawKey::GamepadY: return (held & HidNpadButton_Y) != 0;
            case RawKey::GamepadStart:
            case RawKey::Enter: return (held & HidNpadButton_Plus) != 0;
            default:            return false;
        }
    }

    RawPointerState GetRawPointer() const override { return {}; }

    TextureHandle CreateTexture(int width, int height, const uint8_t* rgbaPixels) override {
        SwitchTexture tex;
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
        m_FrameBuf = static_cast<u32*>(framebufferBegin(&m_Fb, &m_Stride));
        if (!m_FrameBuf) return;
        u32 c = RGBA8_MAXALPHA(clearColor.r, clearColor.g, clearColor.b);
        u32 stridePixels = m_Stride / sizeof(u32);
        std::fill_n(m_FrameBuf, static_cast<size_t>(stridePixels) * FB_H, c);
    }

    void DrawQuad(TextureHandle texture,
                  float srcX, float srcY, float srcW, float srcH,
                  float dstX, float dstY, float dstW, float dstH,
                  Color tint) override {
        if (!m_FrameBuf || dstW <= 0.0f || dstH <= 0.0f) return;
        auto it = m_Textures.find(texture);
        if (it == m_Textures.end()) return;
        const SwitchTexture& tex = it->second;
        u32 stridePixels = m_Stride / sizeof(u32);

        int x0 = std::max(0, static_cast<int>(m_OffsetX + dstX * m_Scale));
        int y0 = std::max(0, static_cast<int>(m_OffsetY + dstY * m_Scale));
        int x1 = std::min(FB_W, static_cast<int>(m_OffsetX + (dstX + dstW) * m_Scale));
        int y1 = std::min(FB_H, static_cast<int>(m_OffsetY + (dstY + dstH) * m_Scale));
        if (x0 >= x1 || y0 >= y1) return;

        if (tex.width == 1 && tex.height == 1) {
            u32 c = RGBA8_MAXALPHA(tint.r, tint.g, tint.b);
            int span = x1 - x0;
            for (int y = y0; y < y1; ++y) {
                std::fill_n(&m_FrameBuf[y * stridePixels + x0], span, c);
            }
            return;
        }

        int32_t uStep = static_cast<int32_t>((srcW / (dstW * m_Scale)) * 65536.0f);
        int32_t vStep = static_cast<int32_t>((srcH / (dstH * m_Scale)) * 65536.0f);
        int32_t uStart = static_cast<int32_t>(srcX * 65536.0f);
        int32_t vCur = static_cast<int32_t>(srcY * 65536.0f);

        for (int y = y0; y < y1; ++y) {
            int sy = std::clamp(vCur >> 16, 0, tex.height - 1);
            const uint8_t* rowPtr = &tex.pixels[static_cast<size_t>(sy * tex.width) * 4];
            u32* dstRow = &m_FrameBuf[y * stridePixels];
            int32_t uCur = uStart;
            for (int x = x0; x < x1; ++x) {
                int sx = std::clamp(uCur >> 16, 0, tex.width - 1);
                const uint8_t* p = &rowPtr[sx * 4];
                if (p[3] >= 128) {
                    uint8_t r = static_cast<uint8_t>((p[0] * tint.r) >> 8);
                    uint8_t g = static_cast<uint8_t>((p[1] * tint.g) >> 8);
                    uint8_t b = static_cast<uint8_t>((p[2] * tint.b) >> 8);
                    dstRow[x] = RGBA8_MAXALPHA(r, g, b);
                }
                uCur += uStep;
            }
            vCur += vStep;
        }
    }

    void EndFrame() override {
        if (m_FrameBuf) {
            framebufferEnd(&m_Fb);
            m_FrameBuf = nullptr;
        }
    }

    bool InitAudio(int /*sampleRate*/, AudioRenderCallback callback) override {
        if (R_FAILED(audoutInitialize())) return false;
        m_AudioInitialized = true;
        m_AudioCallback = std::move(callback);
        if (R_FAILED(audoutStartAudioOut())) {
            audoutExit();
            m_AudioInitialized = false;
            return false;
        }

        m_AudioRunning = true;
        m_AudioThread = std::thread([this]() {
            constexpr size_t frames = 1024;
            constexpr size_t dataSize = frames * 2 * sizeof(int16_t);
            constexpr size_t alignedSize = (dataSize + 0xFFF) & ~0xFFFULL;

            AudioOutBuffer bufs[2]{};
            void* mem[2] = {
                memalign(0x1000, alignedSize),
                memalign(0x1000, alignedSize)
            };

            for (int i = 0; i < 2; ++i) {
                std::memset(mem[i], 0, alignedSize);
                bufs[i].buffer = mem[i];
                bufs[i].buffer_size = alignedSize;
                bufs[i].data_size = dataSize;
                if (m_AudioCallback) {
                    m_AudioCallback(static_cast<int16_t*>(mem[i]), static_cast<int>(frames));
                }
                audoutAppendAudioOutBuffer(&bufs[i]);
            }

            while (m_AudioRunning) {
                AudioOutBuffer* released = nullptr;
                u32 count = 0;
                if (R_SUCCEEDED(audoutWaitPlayFinish(&released, &count, UINT64_MAX)) && released) {
                    if (!m_AudioRunning) break;
                    if (m_AudioCallback) {
                        m_AudioCallback(static_cast<int16_t*>(released->buffer), static_cast<int>(frames));
                    } else {
                        std::memset(released->buffer, 0, dataSize);
                    }
                    audoutAppendAudioOutBuffer(released);
                }
            }

            free(mem[0]);
            free(mem[1]);
        });
        return true;
    }

    void ShutdownAudio() override {
        if (m_AudioInitialized) {
            m_AudioRunning = false;
            audoutStopAudioOut();
            if (m_AudioThread.joinable()) {
                m_AudioThread.join();
            }
            audoutExit();
            m_AudioInitialized = false;
        }
    }

private:
    struct SwitchTexture {
        int width = 0;
        int height = 0;
        std::vector<uint8_t> pixels;
    };

    PadState m_Pad{};
    NWindow* m_Window = nullptr;
    Framebuffer m_Fb{};
    u32* m_FrameBuf = nullptr;
    u32 m_Stride = 0;
    float m_LogicalWidth = 640.0f;
    float m_LogicalHeight = 480.0f;
    float m_Scale = 1.0f;
    float m_OffsetX = 0.0f;
    float m_OffsetY = 0.0f;

    bool m_AudioInitialized = false;
    std::atomic<bool> m_AudioRunning{ false };
    std::thread m_AudioThread;
    AudioRenderCallback m_AudioCallback;

    TextureHandle m_NextTex = 1;
    std::unordered_map<TextureHandle, SwitchTexture> m_Textures;
};

IPlatform* CreatePlatform() {
    return new SwitchPlatform();
}

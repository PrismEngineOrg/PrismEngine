#include "Platform.h"
#include <3ds.h>
#include <citro2d.h>
#include <citro3d.h>
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <unordered_map>

class ThreeDSPlatform : public IPlatform {
public:
    static constexpr float TOP_SCREEN_WIDTH = 400.0f;
    static constexpr float TOP_SCREEN_HEIGHT = 240.0f;
    static constexpr float BOTTOM_SCREEN_WIDTH = 320.0f;
    static constexpr float BOTTOM_SCREEN_HEIGHT = 240.0f;

    bool Init(const char* title, int width, int height) override {
        romfsInit();
        gfxInitDefault();
        C3D_Init(C3D_DEFAULT_CMDBUF_SIZE);
        C2D_Init(C2D_DEFAULT_MAX_OBJECTS);
        C2D_Prepare();

        m_TopTarget = C2D_CreateScreenTarget(GFX_TOP, GFX_LEFT);

        m_LogicalWidth = (width > 0) ? static_cast<float>(width) : TOP_SCREEN_WIDTH;
        m_LogicalHeight = (height > 0) ? static_cast<float>(height) : TOP_SCREEN_HEIGHT;

        float scaleX = TOP_SCREEN_WIDTH / m_LogicalWidth;
        float scaleY = TOP_SCREEN_HEIGHT / m_LogicalHeight;
        m_Scale = std::min(scaleX, scaleY);

        float scaledW = m_LogicalWidth * m_Scale;
        float scaledH = m_LogicalHeight * m_Scale;
        m_OffsetX = (TOP_SCREEN_WIDTH - scaledW) * 0.5f;
        m_OffsetY = (TOP_SCREEN_HEIGHT - scaledH) * 0.5f;

        return true;
    }

    void Shutdown() override {
        C2D_Fini();
        C3D_Fini();
        gfxExit();
        romfsExit();
    }

    bool PollEvents() override {
        hidScanInput();
        u32 kDown = hidKeysDown();
        if ((kDown & KEY_START) && (hidKeysHeld() & KEY_SELECT)) {
            return false;
        }
        return true;
    }

    bool IsRawKeyDown(RawKey key) const override {
        u32 held = hidKeysHeld();
        circlePosition cpad;
        hidCircleRead(&cpad);

        bool up = (held & KEY_UP) != 0 || cpad.dy > 40;
        bool down = (held & KEY_DOWN) != 0 || cpad.dy < -40;
        bool left = (held & KEY_LEFT) != 0 || cpad.dx < -40;
        bool right = (held & KEY_RIGHT) != 0 || cpad.dx > 40;
        bool btnA = (held & KEY_A) != 0;
        bool btnB = (held & KEY_B) != 0;
        bool btnX = (held & KEY_X) != 0;
        bool btnY = (held & KEY_Y) != 0;
        bool btnL = (held & KEY_L) != 0;
        bool btnR = (held & KEY_R) != 0;
        bool btnZL = (held & KEY_ZL) != 0;
        bool btnZR = (held & KEY_ZR) != 0;
        bool btnStart = (held & KEY_START) != 0;
        bool btnSelect = (held & KEY_SELECT) != 0;

        switch (key) {
            case RawKey::Up:
            case RawKey::W:
            case RawKey::GamepadUp:
                return up;
            case RawKey::Down:
            case RawKey::S:
            case RawKey::GamepadDown:
                return down;
            case RawKey::Left:
            case RawKey::A:
            case RawKey::GamepadLeft:
                return left;
            case RawKey::Right:
            case RawKey::D:
            case RawKey::GamepadRight:
                return right;
            case RawKey::Space:
            case RawKey::Enter:
            case RawKey::GamepadA:
                return btnA;
            case RawKey::R:
            case RawKey::GamepadB:
                return btnB;
            case RawKey::GamepadX:
                return btnX;
            case RawKey::GamepadY:
                return btnY;
            case RawKey::GamepadStart:
                return btnStart;
            case RawKey::GamepadSelect:
                return btnSelect;
            case RawKey::Escape:
                return btnStart;
            case RawKey::GamepadL:
                return btnL;
            case RawKey::GamepadR:
                return btnR;
            case RawKey::GamepadZL:
                return btnZL;
            case RawKey::GamepadZR:
                return btnZR;
            default:
                return false;
        }
    }

    RawPointerState GetRawPointer() const override {
        touchPosition pos;
        hidTouchRead(&pos);
        RawPointerState state;
        state.primaryDown = (hidKeysHeld() & KEY_TOUCH) != 0;

        if (state.primaryDown) {
            float touchScale = std::min(BOTTOM_SCREEN_WIDTH / m_LogicalWidth,
                                        BOTTOM_SCREEN_HEIGHT / m_LogicalHeight);
            float touchOffsetX = (BOTTOM_SCREEN_WIDTH - m_LogicalWidth * touchScale) * 0.5f;
            float touchOffsetY = (BOTTOM_SCREEN_HEIGHT - m_LogicalHeight * touchScale) * 0.5f;

            state.x = (static_cast<float>(pos.px) - touchOffsetX) / touchScale;
            state.y = (static_cast<float>(pos.py) - touchOffsetY) / touchScale;
        } else {
            state.x = 0.0f;
            state.y = 0.0f;
        }
        return state;
    }

    TextureHandle CreateTexture(int width, int height, const uint8_t* rgbaPixels) override {
        auto nextPow2 = [](int v) {
            int p = 8;
            while (p < v) p <<= 1;
            return p;
        };
        int powW = nextPow2(width);
        int powH = nextPow2(height);

        ThreeDSTexture tex{};
        tex.width = width;
        tex.height = height;
        tex.powW = powW;
        tex.powH = powH;
        if (!C3D_TexInit(&tex.c3dTex, static_cast<u16>(powW), static_cast<u16>(powH), GPU_RGBA8)) {
            return INVALID_TEXTURE;
        }
        C3D_TexSetFilter(&tex.c3dTex, GPU_NEAREST, GPU_NEAREST);
        std::memset(tex.c3dTex.data, 0, static_cast<size_t>(powW * powH * 4));

        if (rgbaPixels) {
            u32* dst = static_cast<u32*>(tex.c3dTex.data);
            for (int y = 0; y < height; ++y) {
                for (int x = 0; x < width; ++x) {
                    const uint8_t* p = &rgbaPixels[(y * width + x) * 4];
                    u32 abgr = (static_cast<u32>(p[0]) << 24) |
                               (static_cast<u32>(p[1]) << 16) |
                               (static_cast<u32>(p[2]) << 8)  |
                               static_cast<u32>(p[3]);
                    int flippedY = powH - 1 - y;
                    u32 coarseX = static_cast<u32>(x) & ~7u;
                    u32 coarseY = static_cast<u32>(flippedY) & ~7u;
                    u32 fineX = static_cast<u32>(x) & 7u;
                    u32 fineY = static_cast<u32>(flippedY) & 7u;
                    u32 morton = ((fineX & 1u) << 0) | ((fineY & 1u) << 1) |
                                 ((fineX & 2u) << 1) | ((fineY & 2u) << 2) |
                                 ((fineX & 4u) << 2) | ((fineY & 4u) << 3);
                    u32 idx = (coarseY * static_cast<u32>(powW)) + (coarseX * 8u) + morton;
                    dst[idx] = abgr;
                }
            }
        }
        C3D_TexFlush(&tex.c3dTex);

        TextureHandle handle = m_NextTexHandle++;
        m_Textures[handle] = tex;
        return handle;
    }

    TextureHandle CreateTextureFromFile(const char* /*path*/) override {
        return INVALID_TEXTURE;
    }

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

    void DestroyTexture(TextureHandle handle) override {
        auto it = m_Textures.find(handle);
        if (it != m_Textures.end()) {
            C3D_TexDelete(&it->second.c3dTex);
            m_Textures.erase(it);
        }
    }

    void BeginFrame(Color clearColor) override {
        C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
        C2D_SceneBegin(m_TopTarget);

        u32 barColor = C2D_Color32(0, 0, 0, 255);
        u32 bgColor = C2D_Color32(clearColor.r, clearColor.g, clearColor.b, clearColor.a);

        C2D_TargetClear(m_TopTarget, barColor);
        C2D_DrawRectSolid(m_OffsetX, m_OffsetY, 0.0f,
                          m_LogicalWidth * m_Scale, m_LogicalHeight * m_Scale,
                          bgColor);
    }

    void DrawQuad(TextureHandle texture,
                  float srcX, float srcY, float srcW, float srcH,
                  float dstX, float dstY, float dstW, float dstH,
                  Color tint) override {
        float scaledX = m_OffsetX + (dstX * m_Scale);
        float scaledY = m_OffsetY + (dstY * m_Scale);
        float scaledW = dstW * m_Scale;
        float scaledH = dstH * m_Scale;

        auto it = m_Textures.find(texture);
        if (it == m_Textures.end() || (it->second.width == 1 && it->second.height == 1)) {
            u32 color = C2D_Color32(tint.r, tint.g, tint.b, tint.a);
            C2D_DrawRectSolid(scaledX, scaledY, 0.0f, scaledW, scaledH, color);
            return;
        }

        ThreeDSTexture& tex = it->second;
        Tex3DS_SubTexture subtex{};
        subtex.width = static_cast<u16>(srcW);
        subtex.height = static_cast<u16>(srcH);
        subtex.left = srcX / static_cast<float>(tex.powW);
        subtex.right = (srcX + srcW) / static_cast<float>(tex.powW);
        subtex.top = 1.0f - (srcY / static_cast<float>(tex.powH));
        subtex.bottom = 1.0f - ((srcY + srcH) / static_cast<float>(tex.powH));

        C2D_Image img{ &tex.c3dTex, &subtex };
        C2D_ImageTint tintParams{};
        C2D_PlainImageTint(&tintParams, C2D_Color32(tint.r, tint.g, tint.b, tint.a), 1.0f);

        float sx = (srcW > 0.0f) ? (scaledW / srcW) : 1.0f;
        float sy = (srcH > 0.0f) ? (scaledH / srcH) : 1.0f;
        C2D_DrawImageAt(img, scaledX, scaledY, 0.0f, &tintParams, sx, sy);
    }

    void EndFrame() override {
        C3D_FrameEnd(0);
    }

    bool InitAudio(int sampleRate, AudioRenderCallback callback) override {
        if (R_FAILED(ndspInit())) {
            return false;
        }
        m_NdspInitialized = true;
        m_AudioCallback = std::move(callback);

        ndspSetOutputMode(NDSP_OUTPUT_STEREO);
        ndspChnSetInterp(0, NDSP_INTERP_LINEAR);
        ndspChnSetRate(0, static_cast<float>(sampleRate));
        ndspChnSetFormat(0, NDSP_FORMAT_STEREO_PCM16);

        float mix[12] = {};
        mix[0] = 1.0f;
        mix[1] = 1.0f;
        ndspChnSetMix(0, mix);

        constexpr int frames = 1024;
        constexpr int bufBytes = frames * 2 * sizeof(int16_t);
        for (int i = 0; i < 2; ++i) {
            m_AudioBuf[i] = static_cast<int16_t*>(linearAlloc(bufBytes));
            if (!m_AudioBuf[i]) {
                ShutdownAudio();
                return false;
            }
            std::memset(m_AudioBuf[i], 0, bufBytes);
            if (m_AudioCallback) {
                m_AudioCallback(m_AudioBuf[i], frames);
            }
            DSP_FlushDataCache(m_AudioBuf[i], bufBytes);

            std::memset(&m_WaveBuf[i], 0, sizeof(ndspWaveBuf));
            m_WaveBuf[i].data_vaddr = m_AudioBuf[i];
            m_WaveBuf[i].nsamples = frames;
            ndspChnWaveBufAdd(0, &m_WaveBuf[i]);
        }

        ndspSetCallback(&ThreeDSPlatform::ThreeDSAudioCallback, this);
        return true;
    }

    void ShutdownAudio() override {
        if (!m_NdspInitialized) return;
        ndspSetCallback(nullptr, nullptr);
        ndspChnWaveBufClear(0);
        for (int i = 0; i < 2; ++i) {
            if (m_AudioBuf[i]) {
                linearFree(m_AudioBuf[i]);
                m_AudioBuf[i] = nullptr;
            }
        }
        ndspExit();
        m_NdspInitialized = false;
    }

private:
    static void ThreeDSAudioCallback(void* userdata) {
        auto* self = static_cast<ThreeDSPlatform*>(userdata);
        if (!self || !self->m_NdspInitialized) return;

        constexpr int frames = 1024;
        constexpr int bufBytes = frames * 2 * sizeof(int16_t);
        for (int i = 0; i < 2; ++i) {
            if (self->m_WaveBuf[i].status == NDSP_WBUF_DONE) {
                if (self->m_AudioCallback) {
                    self->m_AudioCallback(self->m_AudioBuf[i], frames);
                } else {
                    std::memset(self->m_AudioBuf[i], 0, bufBytes);
                }
                DSP_FlushDataCache(self->m_AudioBuf[i], bufBytes);
                ndspChnWaveBufAdd(0, &self->m_WaveBuf[i]);
            }
        }
    }

    bool m_NdspInitialized = false;
    AudioRenderCallback m_AudioCallback;
    int16_t* m_AudioBuf[2] = { nullptr, nullptr };
    ndspWaveBuf m_WaveBuf[2]{};

    struct ThreeDSTexture {
        C3D_Tex c3dTex{};
        int width = 0;
        int height = 0;
        int powW = 0;
        int powH = 0;
    };

    TextureHandle m_NextTexHandle = 1;
    std::unordered_map<TextureHandle, ThreeDSTexture> m_Textures;

    C3D_RenderTarget* m_TopTarget = nullptr;
    float m_LogicalWidth = TOP_SCREEN_WIDTH;
    float m_LogicalHeight = TOP_SCREEN_HEIGHT;
    float m_Scale = 1.0f;
    float m_OffsetX = 0.0f;
    float m_OffsetY = 0.0f;
};

IPlatform* CreatePlatform() {
    return new ThreeDSPlatform();
}
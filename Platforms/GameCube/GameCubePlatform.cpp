#include "Platform.h"
#include <gccore.h>
#include <ogc/pad.h>
#include <asndlib.h>
#include <ogcsys.h>
#include <malloc.h>
#include <cstdlib>
#include <cstring>
#include <unordered_map>

class GameCubePlatform : public IPlatform {
public:
    bool Init(const char* /*title*/, int width, int height) override {
        VIDEO_Init();
        PAD_Init();
        ASND_Init();

        m_LogicalWidth = (width > 0) ? static_cast<float>(width) : 640.0f;
        m_LogicalHeight = (height > 0) ? static_cast<float>(height) : 480.0f;

        m_RMode = VIDEO_GetPreferredMode(nullptr);
        m_FrameBuffer1 = MEM_K0_TO_K1(SYS_AllocateFramebuffer(m_RMode));
        m_FrameBuffer2 = MEM_K0_TO_K1(SYS_AllocateFramebuffer(m_RMode));

        VIDEO_Configure(m_RMode);
        VIDEO_SetNextFramebuffer(m_FrameBuffer1);
        VIDEO_SetBlack(FALSE);
        VIDEO_Flush();
        VIDEO_WaitVSync();
        if (m_RMode->viTVMode & VI_INTERLACE) VIDEO_WaitVSync();

        constexpr size_t fifoSize = 256 * 1024;
        m_FifoBuffer = memalign(32, fifoSize);
        std::memset(m_FifoBuffer, 0, fifoSize);
        DCFlushRange(m_FifoBuffer, fifoSize);
        GX_Init(m_FifoBuffer, fifoSize);

        GXColor background = { 20, 24, 33, 255 };
        GX_SetCopyClear(background, 0x00ffffff);
        GX_SetViewport(0, 0, m_RMode->fbWidth, m_RMode->efbHeight, 0.0f, 1.0f);

        f32 yscale = static_cast<f32>(m_RMode->xfbHeight) / static_cast<f32>(m_RMode->efbHeight);
        u32 xfbHeight = GX_SetDispCopyYScale(yscale);
        GX_SetScissor(0, 0, m_RMode->fbWidth, m_RMode->efbHeight);
        GX_SetDispCopySrc(0, 0, m_RMode->fbWidth, m_RMode->efbHeight);
        GX_SetDispCopyDst(m_RMode->fbWidth, xfbHeight);
        GX_SetCopyFilter(m_RMode->aa, m_RMode->sample_pattern, GX_TRUE, m_RMode->vfilter);
        GX_SetFieldMode(m_RMode->field_rendering, ((m_RMode->viHeight == 2 * m_RMode->xfbHeight) ? GX_ENABLE : GX_DISABLE));
        GX_SetCullMode(GX_CULL_NONE);
        GX_CopyDisp(m_FrameBuffer1, GX_TRUE);
        GX_SetDispCopyGamma(GX_GM_1_0);

        Mtx44 perspective;
        guOrtho(perspective, 0.0f, m_LogicalHeight, 0.0f, m_LogicalWidth, 0.0f, 300.0f);
        GX_LoadProjectionMtx(perspective, GX_ORTHOGRAPHIC);

        m_CurrentFB = m_FrameBuffer2;
        return true;
    }

    void Shutdown() override {
        ShutdownAudio();
        for (auto& [id, tex] : m_Textures) {
            if (tex.data) free(tex.data);
        }
        m_Textures.clear();
        if (m_FifoBuffer) {
            free(m_FifoBuffer);
            m_FifoBuffer = nullptr;
        }
    }

    bool PollEvents() override {
        PAD_ScanPads();
        u32 held = PAD_ButtonsHeld(0);
        if ((held & PAD_BUTTON_START) && (held & PAD_TRIGGER_Z)) {
            return false;
        }
        return true;
    }

    bool IsRawKeyDown(RawKey key) const override {
        u32 held = PAD_ButtonsHeld(0);
        int stickX = PAD_StickX(0);
        int stickY = PAD_StickY(0);

        switch (key) {
            case RawKey::GamepadUp:
            case RawKey::Up:
            case RawKey::W:
                return (held & PAD_BUTTON_UP) || (stickY > 30);
            case RawKey::GamepadDown:
            case RawKey::Down:
            case RawKey::S:
                return (held & PAD_BUTTON_DOWN) || (stickY < -30);
            case RawKey::GamepadLeft:
            case RawKey::Left:
            case RawKey::A:
                return (held & PAD_BUTTON_LEFT) || (stickX < -30);
            case RawKey::GamepadRight:
            case RawKey::Right:
            case RawKey::D:
                return (held & PAD_BUTTON_RIGHT) || (stickX > 30);
            case RawKey::GamepadA:
            case RawKey::Space:
                return (held & PAD_BUTTON_A) != 0;
            case RawKey::GamepadB:
            case RawKey::R:
                return (held & PAD_BUTTON_B) != 0;
            case RawKey::GamepadX:
                return (held & PAD_BUTTON_X) != 0;
            case RawKey::GamepadY:
                return (held & PAD_BUTTON_Y) != 0;
            case RawKey::GamepadStart:
            case RawKey::Enter:
                return (held & PAD_BUTTON_START) != 0;
            default:
                return false;
        }
    }

    RawPointerState GetRawPointer() const override { return {}; }

    TextureHandle CreateTexture(int width, int height, const uint8_t* rgbaPixels) override {
        int alignedW = (width + 3) & ~3;
        int alignedH = (height + 3) & ~3;
        size_t size = static_cast<size_t>(alignedW * alignedH * 4);
        uint8_t* tiled = static_cast<uint8_t*>(memalign(32, size));
        if (!tiled) return INVALID_TEXTURE;
        std::memset(tiled, 0, size);

        for (int by = 0; by < alignedH; by += 4) {
            for (int bx = 0; bx < alignedW; bx += 4) {
                size_t tileOffset = static_cast<size_t>(((by / 4) * (alignedW / 4) + (bx / 4)) * 64);
                for (int y = 0; y < 4; ++y) {
                    for (int x = 0; x < 4; ++x) {
                        int sx = bx + x;
                        int sy = by + y;
                        uint8_t r = 0, g = 0, b = 0, a = 0;
                        if (sx < width && sy < height && rgbaPixels) {
                            const uint8_t* p = &rgbaPixels[(sy * width + sx) * 4];
                            r = p[0]; g = p[1]; b = p[2]; a = p[3];
                        }
                        size_t idx = tileOffset + static_cast<size_t>((y * 4 + x) * 2);
                        tiled[idx + 0] = a;
                        tiled[idx + 1] = r;
                        tiled[idx + 32] = g;
                        tiled[idx + 33] = b;
                    }
                }
            }
        }
        DCFlushRange(tiled, size);

        GCTexture tex{};
        tex.data = tiled;
        tex.width = width;
        tex.height = height;
        GX_InitTexObj(&tex.obj, tiled, static_cast<u16>(alignedW), static_cast<u16>(alignedH),
                      GX_TF_RGBA8, GX_CLAMP, GX_CLAMP, GX_FALSE);
        GX_InitTexObjFilterMode(&tex.obj, GX_NEAR, GX_NEAR);

        TextureHandle handle = m_NextTexHandle++;
        m_Textures[handle] = tex;
        return handle;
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

    void DestroyTexture(TextureHandle handle) override {
        auto it = m_Textures.find(handle);
        if (it != m_Textures.end()) {
            if (it->second.data) free(it->second.data);
            m_Textures.erase(it);
        }
    }

    void BeginFrame(Color clearColor) override {
        GXColor bg = { clearColor.r, clearColor.g, clearColor.b, clearColor.a };
        GX_SetCopyClear(bg, 0x00ffffff);
        GX_SetViewport(0, 0, m_RMode->fbWidth, m_RMode->efbHeight, 0.0f, 1.0f);

        Mtx mv;
        guMtxIdentity(mv);
        GX_LoadPosMtxImm(mv, GX_PNMTX0);

        GX_ClearVtxDesc();
        GX_SetVtxDesc(GX_VA_POS, GX_DIRECT);
        GX_SetVtxDesc(GX_VA_CLR0, GX_DIRECT);
        GX_SetVtxDesc(GX_VA_TEX0, GX_DIRECT);
        GX_SetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XY, GX_F32, 0);
        GX_SetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
        GX_SetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_F32, 0);

        GX_SetNumChans(1);
        GX_SetNumTexGens(1);
        GX_SetNumTevStages(1);
        GX_SetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
        GX_SetTevOp(GX_TEVSTAGE0, GX_MODULATE);
        GX_SetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
        GX_SetAlphaCompare(GX_GREATER, 0, GX_AOP_AND, GX_ALWAYS, 0);
        GX_SetZMode(GX_FALSE, GX_LEQUAL, GX_FALSE);
    }

    void DrawQuad(TextureHandle texture,
                  float srcX, float srcY, float srcW, float srcH,
                  float dstX, float dstY, float dstW, float dstH,
                  Color tint) override {
        auto it = m_Textures.find(texture);
        if (it == m_Textures.end()) return;

        GCTexture& tex = it->second;
        int alignedW = (tex.width + 3) & ~3;
        int alignedH = (tex.height + 3) & ~3;
        float u0 = srcX / static_cast<float>(alignedW);
        float v0 = srcY / static_cast<float>(alignedH);
        float u1 = (srcX + srcW) / static_cast<float>(alignedW);
        float v1 = (srcY + srcH) / static_cast<float>(alignedH);

        GX_LoadTexObj(&tex.obj, GX_TEXMAP0);
        GX_Begin(GX_QUADS, GX_VTXFMT0, 4);
        GX_Position2f32(dstX, dstY);
        GX_Color4u8(tint.r, tint.g, tint.b, tint.a);
        GX_TexCoord2f32(u0, v0);

        GX_Position2f32(dstX + dstW, dstY);
        GX_Color4u8(tint.r, tint.g, tint.b, tint.a);
        GX_TexCoord2f32(u1, v0);

        GX_Position2f32(dstX + dstW, dstY + dstH);
        GX_Color4u8(tint.r, tint.g, tint.b, tint.a);
        GX_TexCoord2f32(u1, v1);

        GX_Position2f32(dstX, dstY + dstH);
        GX_Color4u8(tint.r, tint.g, tint.b, tint.a);
        GX_TexCoord2f32(u0, v1);
        GX_End();
    }

    void EndFrame() override {
        GX_DrawDone();
        GX_CopyDisp(m_CurrentFB, GX_TRUE);
        GX_Flush();
        VIDEO_SetNextFramebuffer(m_CurrentFB);
        VIDEO_Flush();
        VIDEO_WaitVSync();
        m_CurrentFB = (m_CurrentFB == m_FrameBuffer1) ? m_FrameBuffer2 : m_FrameBuffer1;
    }

    bool InitAudio(int sampleRate, AudioRenderCallback callback) override {
        m_AudioCallback = std::move(callback);
        s_Instance = this;

        constexpr int frames = 1024;
        constexpr int bufBytes = frames * 2 * sizeof(int16_t);
        m_AudioBuf[0] = static_cast<int16_t*>(memalign(32, bufBytes));
        m_AudioBuf[1] = static_cast<int16_t*>(memalign(32, bufBytes));
        if (!m_AudioBuf[0] || !m_AudioBuf[1]) {
            ShutdownAudio();
            return false;
        }

        std::memset(m_AudioBuf[0], 0, bufBytes);
        std::memset(m_AudioBuf[1], 0, bufBytes);
        if (m_AudioCallback) {
            m_AudioCallback(m_AudioBuf[0], frames);
            m_AudioCallback(m_AudioBuf[1], frames);
        }
        DCFlushRange(m_AudioBuf[0], bufBytes);
        DCFlushRange(m_AudioBuf[1], bufBytes);

        m_NextAudioBuf = 1;
        ASND_Pause(0);
        ASND_SetVoice(0, VOICE_STEREO_16BIT, sampleRate, 0,
                      m_AudioBuf[0], bufBytes, 255, 255, &GameCubePlatform::GCAudioCallback);
        return true;
    }

    void ShutdownAudio() override {
        ASND_StopVoice(0);
        ASND_Pause(1);
        s_Instance = nullptr;
        for (int i = 0; i < 2; ++i) {
            if (m_AudioBuf[i]) {
                free(m_AudioBuf[i]);
                m_AudioBuf[i] = nullptr;
            }
        }
    }

private:
    struct GCTexture {
        GXTexObj obj{};
        uint8_t* data = nullptr;
        int width = 0;
        int height = 0;
    };

    static void GCAudioCallback(s32 voice) {
        GameCubePlatform* self = s_Instance;
        if (!self) return;

        constexpr int frames = 1024;
        constexpr int bufBytes = frames * 2 * sizeof(int16_t);
        int idx = self->m_NextAudioBuf;
        int16_t* buf = self->m_AudioBuf[idx];
        if (!buf) return;

        if (self->m_AudioCallback) {
            self->m_AudioCallback(buf, frames);
        } else {
            std::memset(buf, 0, bufBytes);
        }
        DCFlushRange(buf, bufBytes);
        ASND_AddVoice(voice, buf, bufBytes);
        self->m_NextAudioBuf = 1 - idx;
    }

    static inline GameCubePlatform* s_Instance = nullptr;
    AudioRenderCallback m_AudioCallback;
    int16_t* m_AudioBuf[2] = { nullptr, nullptr };
    int m_NextAudioBuf = 0;

    GXRModeObj* m_RMode = nullptr;
    void* m_FrameBuffer1 = nullptr;
    void* m_FrameBuffer2 = nullptr;
    void* m_CurrentFB = nullptr;
    void* m_FifoBuffer = nullptr;
    float m_LogicalWidth = 640.0f;
    float m_LogicalHeight = 480.0f;

    TextureHandle m_NextTexHandle = 1;
    std::unordered_map<TextureHandle, GCTexture> m_Textures;
};

IPlatform* CreatePlatform() {
    return new GameCubePlatform();
}

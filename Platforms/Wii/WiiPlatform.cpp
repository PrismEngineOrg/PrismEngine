#include "Platform.h"
#include <gccore.h>
#include <wiiuse/wpad.h>
#include <ogc/pad.h>
#include <asndlib.h>
#include <ogcsys.h>
#include <malloc.h>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <unordered_map>

class WiiPlatform : public IPlatform {
public:
    bool Init(const char* title, int width, int height) override {
        VIDEO_Init();
        WPAD_Init();
        PAD_Init();
        ASND_Init();

        m_RMode = VIDEO_GetPreferredMode(NULL);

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
        memset(m_FifoBuffer, 0, fifoSize);
        DCFlushRange(m_FifoBuffer, fifoSize);
        GX_Init(m_FifoBuffer, fifoSize);

        GXColor background = { 20, 24, 33, 255 };
        GX_SetCopyClear(background, 0x00ffffff);
        GX_SetViewport(0, 0, m_RMode->fbWidth, m_RMode->efbHeight, 0.0f, 1.0f);

        f32 yscale = (f32)m_RMode->xfbHeight / (f32)m_RMode->efbHeight;
        u32 xfbHeight = GX_SetDispCopyYScale(yscale);
        GX_SetDispCopySrc(0, 0, m_RMode->fbWidth, m_RMode->efbHeight);
        GX_SetDispCopyDst(m_RMode->fbWidth, xfbHeight);
        GX_SetCopyFilter(m_RMode->aa, m_RMode->sample_pattern, GX_TRUE, m_RMode->vfilter);
        GX_SetFieldMode(m_RMode->field_rendering, ((m_RMode->viTVMode & VI_INTERLACE) ? GX_ENABLE : GX_DISABLE));

        GX_SetCullMode(GX_CULL_NONE);
        GX_SetClipMode(GX_CLIP_ENABLE);
        GX_SetZMode(GX_FALSE, GX_LEQUAL, GX_FALSE);
        GX_SetColorUpdate(GX_TRUE);
        GX_SetAlphaUpdate(GX_TRUE);
        GX_SetAlphaCompare(GX_GREATER, 0, GX_AOP_AND, GX_ALWAYS, 0);
        GX_SetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);

        GX_ClearVtxDesc();
        GX_SetVtxDesc(GX_VA_POS, GX_DIRECT);
        GX_SetVtxDesc(GX_VA_CLR0, GX_DIRECT);
        GX_SetVtxDesc(GX_VA_TEX0, GX_DIRECT);

        GX_SetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
        GX_SetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
        GX_SetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_F32, 0);

        GX_SetNumChans(1);
        GX_SetChanCtrl(GX_COLOR0A0, GX_DISABLE, GX_SRC_VTX, GX_SRC_VTX, GX_LIGHTNULL, GX_DF_NONE, GX_AF_NONE);

        GX_SetNumTexGens(1);
        GX_SetTexCoordGen(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY);

        GX_SetNumTevStages(1);
        GX_SetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
        GX_SetTevOp(GX_TEVSTAGE0, GX_MODULATE);

        m_CurrentFB = m_FrameBuffer2;
        return true;
    }

    void Shutdown() override {
        GX_DrawDone();
        ASND_End();
        if (m_FifoBuffer) {
            free(m_FifoBuffer);
            m_FifoBuffer = nullptr;
        }
    }

    bool PollEvents() override {
        WPAD_ScanPads();
        PAD_ScanPads();
        uint32_t wpadHeld = WPAD_ButtonsHeld(0);
        uint16_t padHeld = PAD_ButtonsHeld(0);
        if ((wpadHeld & WPAD_BUTTON_HOME) || (padHeld & PAD_BUTTON_START)) {
            return false;
        }
        return true;
    }

    bool IsRawKeyDown(RawKey key) const override {
        uint32_t wpadHeld = WPAD_ButtonsHeld(0);
        uint16_t padHeld = PAD_ButtonsHeld(0);
        WPADData* wd = WPAD_Data(0);

        bool up = (wpadHeld & WPAD_BUTTON_UP) != 0 || (padHeld & PAD_BUTTON_UP) != 0;
        bool down = (wpadHeld & WPAD_BUTTON_DOWN) != 0 || (padHeld & PAD_BUTTON_DOWN) != 0;
        bool left = (wpadHeld & WPAD_BUTTON_LEFT) != 0 || (padHeld & PAD_BUTTON_LEFT) != 0;
        bool right = (wpadHeld & WPAD_BUTTON_RIGHT) != 0 || (padHeld & PAD_BUTTON_RIGHT) != 0;
        bool btnA = (wpadHeld & WPAD_BUTTON_A) != 0 || (padHeld & PAD_BUTTON_A) != 0 || (wpadHeld & WPAD_BUTTON_1) != 0;
        bool btnB = (wpadHeld & WPAD_BUTTON_B) != 0 || (padHeld & PAD_BUTTON_B) != 0 || (wpadHeld & WPAD_BUTTON_2) != 0;
        bool btnX = (padHeld & PAD_BUTTON_X) != 0;
        bool btnY = (padHeld & PAD_BUTTON_Y) != 0;
        bool btnStart = (wpadHeld & WPAD_BUTTON_PLUS) != 0 || (padHeld & PAD_BUTTON_START) != 0;
        bool btnSelect = (wpadHeld & WPAD_BUTTON_MINUS) != 0;
        bool btnHome = (wpadHeld & WPAD_BUTTON_HOME) != 0;
        bool btnL = (padHeld & PAD_TRIGGER_L) != 0;
        bool btnR = (padHeld & PAD_TRIGGER_R) != 0;

        if (wd) {
            if (wd->exp.type == WPAD_EXP_NUNCHUK) {
                auto& nc = wd->exp.nunchuk;
                if (nc.js.pos.y > 50) up = true;
                if (nc.js.pos.y < -50) down = true;
                if (nc.js.pos.x < -50) left = true;
                if (nc.js.pos.x > 50) right = true;
                if (nc.btns & NUNCHUK_BUTTON_C) btnB = true;
                if (nc.btns & NUNCHUK_BUTTON_Z) btnA = true;
            } else if (wd->exp.type == WPAD_EXP_CLASSIC) {
                auto& cc = wd->exp.classic;
                if (cc.btns & WPAD_CLASSIC_BUTTON_UP) up = true;
                if (cc.btns & WPAD_CLASSIC_BUTTON_DOWN) down = true;
                if (cc.btns & WPAD_CLASSIC_BUTTON_LEFT) left = true;
                if (cc.btns & WPAD_CLASSIC_BUTTON_RIGHT) right = true;
                if (cc.btns & WPAD_CLASSIC_BUTTON_A) btnA = true;
                if (cc.btns & WPAD_CLASSIC_BUTTON_B) btnB = true;
                if (cc.btns & WPAD_CLASSIC_BUTTON_X) btnX = true;
                if (cc.btns & WPAD_CLASSIC_BUTTON_Y) btnY = true;
                if (cc.btns & WPAD_CLASSIC_BUTTON_PLUS) btnStart = true;
                if (cc.btns & WPAD_CLASSIC_BUTTON_MINUS) btnSelect = true;
                if (cc.btns & WPAD_CLASSIC_BUTTON_HOME) btnHome = true;
                if (cc.btns & WPAD_CLASSIC_BUTTON_FULL_L) btnL = true;
                if (cc.btns & WPAD_CLASSIC_BUTTON_FULL_R) btnR = true;
                if (cc.ljs.pos.y > 30) up = true;
                if (cc.ljs.pos.y < -30) down = true;
                if (cc.ljs.pos.x < -30) left = true;
                if (cc.ljs.pos.x > 30) right = true;
            }
        }

        if (PAD_StickY(0) > 30) up = true;
        if (PAD_StickY(0) < -30) down = true;
        if (PAD_StickX(0) < -30) left = true;
        if (PAD_StickX(0) > 30) right = true;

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
            case RawKey::Z:
                return btnB;
            case RawKey::GamepadX:
                return btnX;
            case RawKey::GamepadY:
                return btnY;
            case RawKey::GamepadStart:
            case RawKey::GamepadPlus:
                return btnStart;
            case RawKey::GamepadSelect:
            case RawKey::GamepadMinus:
                return btnSelect;
            case RawKey::Escape:
            case RawKey::GamepadHome:
                return btnHome;
            case RawKey::GamepadL:
                return btnL;
            case RawKey::GamepadR:
                return btnR;
            default:
                return false;
        }
    }

    RawPointerState GetRawPointer() const override {
        RawPointerState state{};
        struct ir_t ir;
        WPAD_IR(0, &ir);
        if (ir.valid) {
            state.x = static_cast<float>(ir.x);
            state.y = static_cast<float>(ir.y);
            state.primaryDown = (WPAD_ButtonsHeld(0) & WPAD_BUTTON_A) != 0;
        }
        return state;
    }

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

        WiiTexture tex{};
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
            if (it->second.data) free(it->second.data);
            m_Textures.erase(it);
        }
    }

    void BeginFrame(Color clearColor) override {
        GXColor bg = { clearColor.r, clearColor.g, clearColor.b, clearColor.a };
        GX_SetCopyClear(bg, 0x00ffffff);
        GX_SetViewport(0, 0, m_RMode->fbWidth, m_RMode->efbHeight, 0.0f, 1.0f);

        Mtx44 ortho;
        guOrtho(ortho, 0.0f, 480.0f, 0.0f, 640.0f, -1.0f, 1.0f);
        GX_LoadProjectionMtx(ortho, GX_ORTHOGRAPHIC);

        Mtx modelView;
        guMtxIdentity(modelView);
        GX_LoadPosMtxImm(modelView, GX_PNMTX0);

        GX_InvVtxCache();
        GX_InvalidateTexAll();
    }

    void DrawQuad(TextureHandle texture,
                  float srcX, float srcY, float srcW, float srcH,
                  float dstX, float dstY, float dstW, float dstH,
                  Color tint) override {
        auto it = m_Textures.find(texture);
        if (it == m_Textures.end()) return;

        WiiTexture& tex = it->second;
        int alignedW = (tex.width + 3) & ~3;
        int alignedH = (tex.height + 3) & ~3;
        float u0 = srcX / static_cast<float>(alignedW);
        float v0 = srcY / static_cast<float>(alignedH);
        float u1 = (srcX + srcW) / static_cast<float>(alignedW);
        float v1 = (srcY + srcH) / static_cast<float>(alignedH);

        GX_LoadTexObj(&tex.obj, GX_TEXMAP0);
        GX_Begin(GX_QUADS, GX_VTXFMT0, 4);

        GX_Position3f32(dstX, dstY, 0.0f);
        GX_Color4u8(tint.r, tint.g, tint.b, tint.a);
        GX_TexCoord2f32(u0, v0);

        GX_Position3f32(dstX + dstW, dstY, 0.0f);
        GX_Color4u8(tint.r, tint.g, tint.b, tint.a);
        GX_TexCoord2f32(u1, v0);

        GX_Position3f32(dstX + dstW, dstY + dstH, 0.0f);
        GX_Color4u8(tint.r, tint.g, tint.b, tint.a);
        GX_TexCoord2f32(u1, v1);

        GX_Position3f32(dstX, dstY + dstH, 0.0f);
        GX_Color4u8(tint.r, tint.g, tint.b, tint.a);
        GX_TexCoord2f32(u0, v1);

        GX_End();
    }

    void EndFrame() override {
        GX_DrawDone();
        GX_CopyDisp(m_CurrentFB, GX_TRUE);
        GX_PixModeSync();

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
                      m_AudioBuf[0], bufBytes, 255, 255, &WiiPlatform::WiiAudioCallback);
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
    static void WiiAudioCallback(s32 voice) {
        WiiPlatform* self = s_Instance;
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

    static inline WiiPlatform* s_Instance = nullptr;
    AudioRenderCallback m_AudioCallback;
    int16_t* m_AudioBuf[2] = { nullptr, nullptr };
    int m_NextAudioBuf = 0;

    struct WiiTexture {
        GXTexObj obj{};
        uint8_t* data = nullptr;
        int width = 0;
        int height = 0;
    };

    TextureHandle m_NextTexHandle = 1;
    std::unordered_map<TextureHandle, WiiTexture> m_Textures;

    GXRModeObj* m_RMode = nullptr;
    void* m_FrameBuffer1 = nullptr;
    void* m_FrameBuffer2 = nullptr;
    void* m_CurrentFB = nullptr;
    void* m_FifoBuffer = nullptr;
};

IPlatform* CreatePlatform() {
    return new WiiPlatform();
}
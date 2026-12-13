#include "Platform.h"
#include <cstring>
#include <unordered_map>
#include <vector>

#ifdef __ANDROID__
#include <EGL/egl.h>
#include <GLES2/gl2.h>
#include <aaudio/AAudio.h>
#include <android/native_window.h>
#endif

class AndroidPlatform : public IPlatform {
public:
    bool Init(const char* /*title*/, int width, int height) override {
        m_Width = width;
        m_Height = height;
#ifdef __ANDROID__
        m_Display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
        if (m_Display != EGL_NO_DISPLAY) {
            eglInitialize(m_Display, nullptr, nullptr);
        }
#endif
        return true;
    }

    void Shutdown() override {
        ShutdownAudio();
#ifdef __ANDROID__
        for (auto& [id, tex] : m_GlTextures) {
            glDeleteTextures(1, &tex);
        }
        m_GlTextures.clear();
        if (m_Display != EGL_NO_DISPLAY) {
            eglMakeCurrent(m_Display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
            if (m_Context != EGL_NO_CONTEXT) eglDestroyContext(m_Display, m_Context);
            if (m_Surface != EGL_NO_SURFACE) eglDestroySurface(m_Display, m_Surface);
            eglTerminate(m_Display);
            m_Display = EGL_NO_DISPLAY;
        }
#endif
        m_Textures.clear();
    }

    bool PollEvents() override { return true; }
    bool IsRawKeyDown(RawKey /*key*/) const override { return false; }
    RawPointerState GetRawPointer() const override { return m_Pointer; }

    TextureHandle CreateTexture(int width, int height, const uint8_t* rgbaPixels) override {
        TextureHandle h = m_NextTex++;
        m_Textures[h] = { width, height };
#ifdef __ANDROID__
        GLuint glTex = 0;
        glGenTextures(1, &glTex);
        glBindTexture(GL_TEXTURE_2D, glTex);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgbaPixels);
        m_GlTextures[h] = glTex;
#else
        (void)rgbaPixels;
#endif
        return h;
    }

    TextureHandle CreateTextureFromFile(const char* /*path*/) override { return INVALID_TEXTURE; }

    void GetTextureSize(TextureHandle handle, int& width, int& height) override {
        auto it = m_Textures.find(handle);
        if (it != m_Textures.end()) {
            width = it->second.first;
            height = it->second.second;
        } else {
            width = 0;
            height = 0;
        }
    }

    void DestroyTexture(TextureHandle handle) override {
        m_Textures.erase(handle);
#ifdef __ANDROID__
        auto it = m_GlTextures.find(handle);
        if (it != m_GlTextures.end()) {
            glDeleteTextures(1, &it->second);
            m_GlTextures.erase(it);
        }
#endif
    }

    void BeginFrame(Color clearColor) override {
#ifdef __ANDROID__
        glClearColor(clearColor.r / 255.0f, clearColor.g / 255.0f, clearColor.b / 255.0f, clearColor.a / 255.0f);
        glClear(GL_COLOR_BUFFER_BIT);
#else
        (void)clearColor;
#endif
    }

    void DrawQuad(TextureHandle /*texture*/, float /*srcX*/, float /*srcY*/, float /*srcW*/, float /*srcH*/,
                  float /*dstX*/, float /*dstY*/, float /*dstW*/, float /*dstH*/, Color /*tint*/) override {}

    void EndFrame() override {
#ifdef __ANDROID__
        if (m_Display != EGL_NO_DISPLAY && m_Surface != EGL_NO_SURFACE) {
            eglSwapBuffers(m_Display, m_Surface);
        }
#endif
    }

    bool InitAudio(int sampleRate, AudioRenderCallback callback) override {
        m_AudioCallback = std::move(callback);
#ifdef __ANDROID__
        AAudioStreamBuilder* builder = nullptr;
        if (AAudio_createStreamBuilder(&builder) != AAUDIO_OK) return false;
        AAudioStreamBuilder_setSampleRate(builder, sampleRate);
        AAudioStreamBuilder_setChannelCount(builder, 2);
        AAudioStreamBuilder_setFormat(builder, AAUDIO_FORMAT_PCM_I16);
        AAudioStreamBuilder_setDataCallback(builder, &AndroidPlatform::AudioDataCallback, this);
        aaudio_result_t res = AAudioStreamBuilder_openStream(builder, &m_AudioStream);
        AAudioStreamBuilder_delete(builder);
        if (res != AAUDIO_OK || !m_AudioStream) return false;
        AAudioStream_requestStart(m_AudioStream);
#else
        (void)sampleRate;
#endif
        return true;
    }

    void ShutdownAudio() override {
#ifdef __ANDROID__
        if (m_AudioStream) {
            AAudioStream_requestStop(m_AudioStream);
            AAudioStream_close(m_AudioStream);
            m_AudioStream = nullptr;
        }
#endif
    }

private:
#ifdef __ANDROID__
    static aaudio_data_callback_result_t AudioDataCallback(
        AAudioStream* /*stream*/, void* userData, void* audioData, int32_t numFrames) {
        auto* self = static_cast<AndroidPlatform*>(userData);
        if (self && self->m_AudioCallback) {
            self->m_AudioCallback(static_cast<int16_t*>(audioData), numFrames);
        } else {
            std::memset(audioData, 0, static_cast<size_t>(numFrames) * 2 * sizeof(int16_t));
        }
        return AAUDIO_CALLBACK_RESULT_CONTINUE;
    }

    EGLDisplay m_Display = EGL_NO_DISPLAY;
    EGLSurface m_Surface = EGL_NO_SURFACE;
    EGLContext m_Context = EGL_NO_CONTEXT;
    AAudioStream* m_AudioStream = nullptr;
    std::unordered_map<TextureHandle, GLuint> m_GlTextures;
#endif

    int m_Width = 0;
    int m_Height = 0;
    RawPointerState m_Pointer{};
    AudioRenderCallback m_AudioCallback;
    TextureHandle m_NextTex = 1;
    std::unordered_map<TextureHandle, std::pair<int, int>> m_Textures;
};

IPlatform* CreatePlatform() {
    return new AndroidPlatform();
}

#include "Platform.h"
#include <cstring>
#include <unordered_map>

#ifdef __APPLE__
#include <AudioToolbox/AudioToolbox.h>
#endif

class iOSPlatform : public IPlatform {
public:
    bool Init(const char* /*title*/, int width, int height) override {
        m_Width = width;
        m_Height = height;
        return true;
    }

    void Shutdown() override {
        ShutdownAudio();
        m_Textures.clear();
    }

    bool PollEvents() override { return true; }
    bool IsRawKeyDown(RawKey /*key*/) const override { return false; }
    RawPointerState GetRawPointer() const override { return m_Pointer; }

    TextureHandle CreateTexture(int width, int height, const uint8_t* /*rgbaPixels*/) override {
        TextureHandle h = m_NextTex++;
        m_Textures[h] = { width, height };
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

    void DestroyTexture(TextureHandle handle) override { m_Textures.erase(handle); }
    void BeginFrame(Color /*clearColor*/) override {}
    void DrawQuad(TextureHandle /*texture*/, float /*srcX*/, float /*srcY*/, float /*srcW*/, float /*srcH*/,
                  float /*dstX*/, float /*dstY*/, float /*dstW*/, float /*dstH*/, Color /*tint*/) override {}
    void EndFrame() override {}

    bool InitAudio(int sampleRate, AudioRenderCallback callback) override {
        m_AudioCallback = std::move(callback);
#ifdef __APPLE__
        AudioStreamBasicDescription desc{};
        desc.mSampleRate = static_cast<Float64>(sampleRate);
        desc.mFormatID = kAudioFormatLinearPCM;
        desc.mFormatFlags = kAudioFormatFlagIsSignedInteger | kAudioFormatFlagIsPacked;
        desc.mFramesPerPacket = 1;
        desc.mChannelsPerFrame = 2;
        desc.mBitsPerChannel = 16;
        desc.mBytesPerPacket = 4;
        desc.mBytesPerFrame = 4;

        if (AudioQueueNewOutput(&desc, &iOSPlatform::AQCallback, this, nullptr, nullptr, 0, &m_AudioQueue) != noErr) {
            return false;
        }
        constexpr UInt32 bufBytes = 1024 * 4;
        for (int i = 0; i < 2; ++i) {
            AudioQueueAllocateBuffer(m_AudioQueue, bufBytes, &m_AudioBuffers[i]);
            AQCallback(this, m_AudioQueue, m_AudioBuffers[i]);
        }
        AudioQueueStart(m_AudioQueue, nullptr);
#else
        (void)sampleRate;
#endif
        return true;
    }

    void ShutdownAudio() override {
#ifdef __APPLE__
        if (m_AudioQueue) {
            AudioQueueStop(m_AudioQueue, true);
            AudioQueueDispose(m_AudioQueue, true);
            m_AudioQueue = nullptr;
        }
#endif
    }

private:
#ifdef __APPLE__
    static void AQCallback(void* userData, AudioQueueRef queue, AudioQueueBufferRef buf) {
        auto* self = static_cast<iOSPlatform*>(userData);
        int frames = static_cast<int>(buf->mAudioDataBytesCapacity / 4);
        if (self && self->m_AudioCallback) {
            self->m_AudioCallback(static_cast<int16_t*>(buf->mAudioData), frames);
        } else {
            std::memset(buf->mAudioData, 0, buf->mAudioDataBytesCapacity);
        }
        buf->mAudioDataByteSize = buf->mAudioDataBytesCapacity;
        AudioQueueEnqueueBuffer(queue, buf, 0, nullptr);
    }

    AudioQueueRef m_AudioQueue = nullptr;
    AudioQueueBufferRef m_AudioBuffers[2] = { nullptr, nullptr };
#endif

    int m_Width = 0;
    int m_Height = 0;
    RawPointerState m_Pointer{};
    AudioRenderCallback m_AudioCallback;
    TextureHandle m_NextTex = 1;
    std::unordered_map<TextureHandle, std::pair<int, int>> m_Textures;
};

IPlatform* CreatePlatform() {
    return new iOSPlatform();
}

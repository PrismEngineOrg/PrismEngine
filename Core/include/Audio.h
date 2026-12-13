#pragma once
#include <cstdint>
#include <vector>
#include <mutex>
#include <cmath>
#include <algorithm>
#include <string>
#include <cstdio>

struct SoundClip {
    int sampleRate = 44100;
    std::vector<int16_t> monoSamples;

    static SoundClip CreateSynthTone(float startFreq, float endFreq, float durationSec, float volume = 0.4f, int sampleRate = 44100) {
        SoundClip clip;
        clip.sampleRate = sampleRate;
        int totalSamples = static_cast<int>(durationSec * sampleRate);
        clip.monoSamples.resize(totalSamples);

        float phase = 0.0f;
        for (int i = 0; i < totalSamples; ++i) {
            float t = static_cast<float>(i) / totalSamples;
            float freq = startFreq + (endFreq - startFreq) * t;
            float envelope = 1.0f - t;
            phase += (2.0f * 3.14159265f * freq) / sampleRate;
            float sample = (std::sin(phase) >= 0.0f ? 1.0f : -1.0f) * volume * envelope;
            clip.monoSamples[i] = static_cast<int16_t>(sample * 32767.0f);
        }
        return clip;
    }

    static SoundClip FromWavFile(const std::string& path) {
        SoundClip clip;
        FILE* f = std::fopen(path.c_str(), "rb");
        if (!f) return clip;

        char header[44];
        if (std::fread(header, 1, 44, f) != 44) {
            std::fclose(f);
            return clip;
        }

        int sampleRate = *reinterpret_cast<int*>(&header[24]);
        int dataSize = *reinterpret_cast<int*>(&header[40]);

        if (sampleRate > 0 && dataSize > 0) {
            clip.sampleRate = sampleRate;
            clip.monoSamples.resize(dataSize / sizeof(int16_t));
            std::fread(clip.monoSamples.data(), 1, dataSize, f);
        }
        std::fclose(f);
        return clip;
    }
};

class AudioSystem {
public:
    void Play(const SoundClip* clip, float volume = 1.0f, float pitch = 1.0f, bool loop = false) {
        if (!clip || clip->monoSamples.empty()) return;
        std::lock_guard<std::mutex> lock(m_Mutex);
        m_Voices.push_back({ clip, 0.0, volume, pitch, loop });
    }

    void StopAll() {
        std::lock_guard<std::mutex> lock(m_Mutex);
        m_Voices.clear();
    }

    void MixStereo(int16_t* outSamples, int frameCount) {
        std::lock_guard<std::mutex> lock(m_Mutex);

        for (int i = 0; i < frameCount; ++i) {
            int32_t mixL = 0;
            int32_t mixR = 0;

            for (size_t v = 0; v < m_Voices.size(); ) {
                auto& voice = m_Voices[v];
                size_t idx = static_cast<size_t>(voice.cursor);

                if (idx >= voice.clip->monoSamples.size()) {
                    if (voice.loop) {
                        voice.cursor = 0.0;
                        idx = 0;
                    } else {
                        m_Voices.erase(m_Voices.begin() + v);
                        continue;
                    }
                }

                int32_t sample = static_cast<int32_t>(voice.clip->monoSamples[idx] * voice.volume);
                mixL += sample;
                mixR += sample;

                voice.cursor += voice.pitch;
                ++v;
            }

            outSamples[i * 2 + 0] = static_cast<int16_t>(std::clamp<int32_t>(mixL, -32768, 32767));
            outSamples[i * 2 + 1] = static_cast<int16_t>(std::clamp<int32_t>(mixR, -32768, 32767));
        }
    }

private:
    struct Voice {
        const SoundClip* clip;
        double cursor;
        float volume;
        float pitch;
        bool loop;
    };

    std::vector<Voice> m_Voices;
    std::mutex m_Mutex;
};

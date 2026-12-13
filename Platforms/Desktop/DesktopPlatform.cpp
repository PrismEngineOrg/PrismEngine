#include "Platform.h"
#include <SDL3/SDL.h>
#include <unordered_map>
#include <vector>

class DesktopPlatform : public IPlatform {
public:
    bool Init(const char* title, int width, int height) override {
        if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMEPAD)) {
            return false;
        }
        return SDL_CreateWindowAndRenderer(title, width, height, 0, &m_Window, &m_Renderer);
    }

    void Shutdown() override {
        for (auto& [id, tex] : m_Textures) {
            if (tex) SDL_DestroyTexture(tex);
        }
        m_Textures.clear();
        m_TextureSizes.clear();

        if (m_Renderer) SDL_DestroyRenderer(m_Renderer);
        if (m_Window) SDL_DestroyWindow(m_Window);
        SDL_Quit();
    }

    bool PollEvents() override {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_EVENT_QUIT) return false;
        }
        return true;
    }

    bool IsRawKeyDown(RawKey key) const override {
        const bool* state = SDL_GetKeyboardState(nullptr);
        switch (key) {
            case RawKey::W:      return state[SDL_SCANCODE_W];
            case RawKey::A:      return state[SDL_SCANCODE_A];
            case RawKey::S:      return state[SDL_SCANCODE_S];
            case RawKey::D:      return state[SDL_SCANCODE_D];
            case RawKey::Up:     return state[SDL_SCANCODE_UP];
            case RawKey::Down:   return state[SDL_SCANCODE_DOWN];
            case RawKey::Left:   return state[SDL_SCANCODE_LEFT];
            case RawKey::Right:  return state[SDL_SCANCODE_RIGHT];
            case RawKey::Space:  return state[SDL_SCANCODE_SPACE];
            case RawKey::Enter:  return state[SDL_SCANCODE_RETURN];
            case RawKey::Escape: return state[SDL_SCANCODE_ESCAPE];
            case RawKey::Shift:  return state[SDL_SCANCODE_LSHIFT] || state[SDL_SCANCODE_RSHIFT];
            case RawKey::Z:      return state[SDL_SCANCODE_Z];
            case RawKey::X:      return state[SDL_SCANCODE_X];
            case RawKey::C:      return state[SDL_SCANCODE_C];
            case RawKey::R:      return state[SDL_SCANCODE_R];
            default:             return false;
        }
    }

    RawPointerState GetRawPointer() const override {
        RawPointerState ptr;
        SDL_MouseButtonFlags buttons = SDL_GetMouseState(&ptr.x, &ptr.y);
        ptr.primaryDown = (buttons & SDL_BUTTON_LMASK) != 0;
        ptr.secondaryDown = (buttons & SDL_BUTTON_RMASK) != 0;
        return ptr;
    }

    TextureHandle CreateTexture(int width, int height, const uint8_t* rgbaPixels) override {
        SDL_Texture* tex = SDL_CreateTexture(
            m_Renderer,
            SDL_PIXELFORMAT_RGBA32,
            SDL_TEXTUREACCESS_STATIC,
            width,
            height
        );
        if (!tex) return INVALID_TEXTURE;

        SDL_UpdateTexture(tex, nullptr, rgbaPixels, width * 4);
        SDL_SetTextureScaleMode(tex, SDL_SCALEMODE_NEAREST);
        SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);

        TextureHandle handle = m_NextTexHandle++;
        m_Textures[handle] = tex;
        m_TextureSizes[handle] = { width, height };
        return handle;
    }

    TextureHandle CreateTextureFromFile(const char* path) override {
        SDL_Surface* surface = SDL_LoadBMP(path);
        if (!surface) return INVALID_TEXTURE;

        SDL_Surface* formatted = SDL_ConvertSurface(surface, SDL_PIXELFORMAT_RGBA32);
        SDL_DestroySurface(surface);
        if (!formatted) return INVALID_TEXTURE;

        SDL_Texture* tex = SDL_CreateTexture(
            m_Renderer,
            SDL_PIXELFORMAT_RGBA32,
            SDL_TEXTUREACCESS_STATIC,
            formatted->w,
            formatted->h
        );
        if (!tex) {
            SDL_DestroySurface(formatted);
            return INVALID_TEXTURE;
        }

        SDL_UpdateTexture(tex, nullptr, formatted->pixels, formatted->pitch);
        SDL_SetTextureScaleMode(tex, SDL_SCALEMODE_NEAREST);
        SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);

        int w = formatted->w;
        int h = formatted->h;
        SDL_DestroySurface(formatted);

        TextureHandle handle = m_NextTexHandle++;
        m_Textures[handle] = tex;
        m_TextureSizes[handle] = { w, h };
        return handle;
    }

    void GetTextureSize(TextureHandle handle, int& width, int& height) override {
        auto it = m_TextureSizes.find(handle);
        if (it != m_TextureSizes.end()) {
            width = it->second.first;
            height = it->second.second;
        } else {
            width = 0;
            height = 0;
        }
    }

    void DestroyTexture(TextureHandle handle) override {
        auto it = m_Textures.find(handle);
        if (it != m_Textures.end()) {
            SDL_DestroyTexture(it->second);
            m_Textures.erase(it);
        }
        m_TextureSizes.erase(handle);
    }

    void BeginFrame(Color c) override {
        SDL_SetRenderDrawColor(m_Renderer, c.r, c.g, c.b, c.a);
        SDL_RenderClear(m_Renderer);
    }

    void DrawQuad(TextureHandle texture,
                  float srcX, float srcY, float srcW, float srcH,
                  float dstX, float dstY, float dstW, float dstH,
                  Color tint) override {
        auto it = m_Textures.find(texture);
        if (it == m_Textures.end()) return;

        SDL_Texture* tex = it->second;
        SDL_SetTextureColorMod(tex, tint.r, tint.g, tint.b);
        SDL_SetTextureAlphaMod(tex, tint.a);

        SDL_FRect src{ srcX, srcY, srcW, srcH };
        SDL_FRect dst{ dstX, dstY, dstW, dstH };
        SDL_RenderTexture(m_Renderer, tex, &src, &dst);
    }

    void EndFrame() override {
        SDL_RenderPresent(m_Renderer);
    }

    bool InitAudio(int sampleRate, AudioRenderCallback callback) override {
        m_AudioCallback = std::move(callback);

        SDL_AudioSpec spec{};
        spec.format = SDL_AUDIO_S16;
        spec.channels = 2;
        spec.freq = sampleRate;

        m_AudioStream = SDL_OpenAudioDeviceStream(
            SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK,
            &spec,
            &DesktopPlatform::SDLAudioCallback,
            this
        );

        if (!m_AudioStream) return false;
        SDL_ResumeAudioStreamDevice(m_AudioStream);
        return true;
    }

    void ShutdownAudio() override {
        if (m_AudioStream) {
            SDL_DestroyAudioStream(m_AudioStream);
            m_AudioStream = nullptr;
        }
    }

private:
    static void SDLCALL SDLAudioCallback(void* userdata, SDL_AudioStream* stream, int additionalAmount, int /*totalAmount*/) {
        auto* self = static_cast<DesktopPlatform*>(userdata);
        if (!self || !self->m_AudioCallback || additionalAmount <= 0) return;

        int sampleCount = additionalAmount / static_cast<int>(sizeof(int16_t));
        int frameCount = sampleCount / 2;

        self->m_AudioScratch.resize(sampleCount);
        self->m_AudioCallback(self->m_AudioScratch.data(), frameCount);
        SDL_PutAudioStreamData(stream, self->m_AudioScratch.data(), additionalAmount);
    }

    SDL_Window* m_Window = nullptr;
    SDL_Renderer* m_Renderer = nullptr;

    TextureHandle m_NextTexHandle = 1;
    std::unordered_map<TextureHandle, SDL_Texture*> m_Textures;
    std::unordered_map<TextureHandle, std::pair<int, int>> m_TextureSizes;

    SDL_AudioStream* m_AudioStream = nullptr;
    AudioRenderCallback m_AudioCallback;
    std::vector<int16_t> m_AudioScratch;
};

IPlatform* CreatePlatform() {
    return new DesktopPlatform();
}

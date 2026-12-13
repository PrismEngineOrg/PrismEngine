#pragma once
#include "Platform.h"
#include <string>
#include <memory>

class Texture {
public:
    Texture(IPlatform* platform, int w, int h, const uint8_t* rgbaPixels);
    Texture(IPlatform* platform, const std::string& filePath);
    ~Texture();

    Texture(const Texture&) = delete;
    Texture& operator=(const Texture&) = delete;

    TextureHandle GetHandle() const { return m_Handle; }
    int GetWidth() const { return m_Width; }
    int GetHeight() const { return m_Height; }

private:
    IPlatform* m_Platform = nullptr;
    TextureHandle m_Handle = INVALID_TEXTURE;
    int m_Width = 0;
    int m_Height = 0;
};

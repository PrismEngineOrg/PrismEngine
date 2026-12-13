#include "Graphics/Texture.h"

Texture::Texture(IPlatform* platform, int w, int h, const uint8_t* rgbaPixels)
    : m_Platform(platform), m_Width(w), m_Height(h) {
    if (m_Platform) {
        m_Handle = m_Platform->CreateTexture(w, h, rgbaPixels);
    }
}

Texture::Texture(IPlatform* platform, const std::string& filePath)
    : m_Platform(platform) {
    if (m_Platform) {
        m_Handle = m_Platform->CreateTextureFromFile(filePath.c_str());
        m_Platform->GetTextureSize(m_Handle, m_Width, m_Height);
    }
}

Texture::~Texture() {
    if (m_Platform && m_Handle != INVALID_TEXTURE) {
        m_Platform->DestroyTexture(m_Handle);
    }
}

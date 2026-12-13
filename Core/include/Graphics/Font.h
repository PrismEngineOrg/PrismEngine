#pragma once
#include "Vec2.h"
#include "Texture.h"
#include "Platform.h"
#include <string>
#include <vector>

#if PRISM_ENABLE_TTF
#include "../stb_truetype.h"
#endif

class IFont {
public:
    virtual ~IFont() = default;
    virtual void Draw(IPlatform* platform, const std::string& text, Vec2 pos, float scale, Color color, Vec2 cameraPos) = 0;
};

class BitmapFont : public IFont {
public:
    void Draw(IPlatform* platform, const std::string& text, Vec2 pos, float scale, Color color, Vec2 cameraPos) override;
};

#if PRISM_ENABLE_TTF
class TrueTypeFont : public IFont {
public:
    TrueTypeFont(IPlatform* platform, const std::string& ttfFilePath, float fontSize = 32.0f);
    ~TrueTypeFont() override;

    bool LoadFont(const std::string& path, float fontSize);
    void Draw(IPlatform* platform, const std::string& text, Vec2 pos, float scale, Color color, Vec2 cameraPos) override;
    TextureHandle GetTextureHandle() const { return m_FontTextureHandle; }

private:
    IPlatform* m_Platform = nullptr;
    std::vector<char> m_FontBuffer;
    stbtt_fontinfo m_FontInfo{};
    std::vector<stbtt_bakedchar> m_BakedChars;
    int m_BakeCharCount = 0;
    float m_FontSize = 32.0f;
    TextureHandle m_FontTextureHandle = INVALID_TEXTURE;
    Texture* m_FontTexture = nullptr;
};
#endif

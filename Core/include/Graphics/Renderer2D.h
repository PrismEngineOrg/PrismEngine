#pragma once
#include "Vec2.h"
#include "Texture.h"
#include "Sprite.h"
#include "Font.h"
#include "Shader.h"
#include <memory>
#include <string>

class Renderer2D {
public:
    void Init(IPlatform* platform);
    void Shutdown();

    std::shared_ptr<Texture> CreateTexture(int w, int h, const uint8_t* rgbaPixels);

    void SetCameraPosition(Vec2 pos) { m_CameraPos = pos; }
    Vec2 GetCameraPosition() const { return m_CameraPos; }

    void SetFont(IFont* font) { m_CurrentFont = font; }
    IFont* GetCurrentFont() const { return m_CurrentFont; }
#if PRISM_ENABLE_TTF
    TrueTypeFont* GetTrueTypeFont() const { return m_TtfFont.get(); }
#endif
    BitmapFont* GetBitmapFont() const { return m_BitmapFont.get(); }

#if PRISM_ENABLE_SHADERS
    void SetShader(Shader* shader);
#endif

    void DrawRect(Vec2 pos, Vec2 size, Color color);
    void DrawSprite(const Sprite& sprite, Vec2 pos, Vec2 scale = { 1.0f, 1.0f });
    void DrawText(const std::string& text, Vec2 pos, float scale = 1.0f, Color color = { 255, 255, 255, 255 });

private:
    void DrawBitmapText(const std::string& text, Vec2 pos, float scale, Color color);
    void DrawChar(char c, Vec2 pos, float scale, Color color);
    static uint32_t GetCharBits(char c);

    IPlatform* m_Platform = nullptr;
    std::shared_ptr<Texture> m_WhiteTex;
    Vec2 m_CameraPos{ 0.0f, 0.0f };

#if PRISM_ENABLE_TTF
    std::unique_ptr<TrueTypeFont> m_TtfFont;
#endif
    std::unique_ptr<BitmapFont> m_BitmapFont;
    IFont* m_CurrentFont = nullptr;
};

#include "Graphics/Renderer2D.h"

void Renderer2D::Init(IPlatform* platform) {
    m_Platform = platform;
    uint8_t whitePixel[4] = { 255, 255, 255, 255 };
    m_WhiteTex = std::make_shared<Texture>(platform, 1, 1, whitePixel);

    m_BitmapFont = std::make_unique<BitmapFont>();
#if PRISM_ENABLE_TTF
    std::string defaultTtf = "assets/fonts/arial.ttf";
    m_TtfFont = std::make_unique<TrueTypeFont>(platform, defaultTtf, 24.0f);
    if (m_TtfFont && m_TtfFont->GetTextureHandle() != INVALID_TEXTURE) {
        m_CurrentFont = m_TtfFont.get();
    } else {
        m_CurrentFont = m_BitmapFont.get();
    }
#else
    m_CurrentFont = m_BitmapFont.get();
#endif
}

void Renderer2D::Shutdown() {
    m_WhiteTex.reset();
#if PRISM_ENABLE_TTF
    m_TtfFont.reset();
#endif
    m_BitmapFont.reset();
    m_CurrentFont = nullptr;
}

void Renderer2D::SetScreen(ScreenId screen) {
    if (m_Platform) m_Platform->SelectScreen(screen);
}

ScreenInfo Renderer2D::GetScreenInfo(ScreenId screen) const {
    return m_Platform ? m_Platform->GetScreenInfo(screen) : ScreenInfo{};
}

std::shared_ptr<Texture> Renderer2D::CreateTexture(int w, int h, const uint8_t* rgbaPixels) {
    return std::make_shared<Texture>(m_Platform, w, h, rgbaPixels);
}

#if PRISM_ENABLE_SHADERS
void Renderer2D::SetShader(Shader* shader) {
    if (!m_Platform) return;
    m_Platform->BindShader(shader ? shader->GetHandle() : INVALID_SHADER);
}
#endif

void Renderer2D::DrawRect(Vec2 pos, Vec2 size, Color color) {
    m_Platform->DrawQuad(
        m_WhiteTex->GetHandle(),
        0.0f, 0.0f, 1.0f, 1.0f,
        pos.x - m_CameraPos.x, pos.y - m_CameraPos.y,
        size.x, size.y,
        color
    );
}

void Renderer2D::DrawSprite(const Sprite& sprite, Vec2 pos, Vec2 scale) {
    if (!sprite.texture) return;
    m_Platform->DrawQuad(
        sprite.texture->GetHandle(),
        sprite.srcX, sprite.srcY, sprite.srcW, sprite.srcH,
        pos.x - m_CameraPos.x, pos.y - m_CameraPos.y,
        sprite.srcW * scale.x, sprite.srcH * scale.y,
        sprite.tint
    );
}

void Renderer2D::DrawText(const std::string& text, Vec2 pos, float scale, Color color) {
#if defined(__3DS__)
    if (m_Platform && m_Platform->DrawPlatformText(
            text, pos.x - m_CameraPos.x, pos.y - m_CameraPos.y, scale, color)) {
        return;
    }
#endif
    if (m_CurrentFont) {
        if (dynamic_cast<BitmapFont*>(m_CurrentFont)) {
            DrawBitmapText(text, pos, scale, color);
        } else {
            m_CurrentFont->Draw(m_Platform, text, pos, scale, color, m_CameraPos);
        }
    } else {
        DrawBitmapText(text, pos, scale, color);
    }
}

void Renderer2D::DrawBitmapText(const std::string& text, Vec2 pos, float scale, Color color) {
    (void)color;
    const float charW = 8.0f * scale;
    const float panelH = 12.0f * scale;
    const float lineGap = 2.0f * scale;
    float py = pos.y;

    size_t start = 0;
    while (start <= text.size()) {
        const size_t end = text.find('\n', start);
        const size_t length = (end == std::string::npos ? text.size() : end) - start;
        if (length > 0) {
            const float panelW = static_cast<float>(length) * charW;
            DrawRect({ pos.x, py }, { panelW, panelH }, { 18, 10, 30, 245 });
            DrawRect({ pos.x, py }, { panelW, 2.0f * scale }, { 142, 72, 220, 255 });
            DrawRect({ pos.x + 2.0f * scale, py + 5.0f * scale },
                     { panelW - 4.0f * scale, 2.0f * scale }, { 92, 48, 150, 255 });
        }
        if (end == std::string::npos) break;
        start = end + 1;
        py += panelH + lineGap;
    }
}


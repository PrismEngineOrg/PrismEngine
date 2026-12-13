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
    float px = pos.x;
    float py = pos.y;
    float charSize = 8.0f * scale;

    for (char c : text) {
        if (c == '\n') {
            px = pos.x;
            py += charSize + 4.0f * scale;
            continue;
        }
        DrawChar(c, { px, py }, scale, color);
        px += charSize + 2.0f * scale;
    }
}

void Renderer2D::DrawChar(char c, Vec2 pos, float scale, Color color) {
    uint32_t bits = GetCharBits(c);
    float pSize = 2.0f * scale;
    for (int row = 0; row < 5; ++row) {
        for (int col = 0; col < 4; ++col) {
            if ((bits >> (row * 4 + col)) & 1) {
                DrawRect({ pos.x + col * pSize, pos.y + row * pSize }, { pSize, pSize }, color);
            }
        }
    }
}

uint32_t Renderer2D::GetCharBits(char c) {
    switch (c) {
        case 'A': case 'a': return 0x69F99;
        case 'B': case 'b': return 0xEE9E9;
        case 'C': case 'c': return 0x78887;
        case 'D': case 'd': return 0xEE99E;
        case 'E': case 'e': return 0xF8E8F;
        case 'F': case 'f': return 0xF8E88;
        case 'G': case 'g': return 0x78B97;
        case 'H': case 'h': return 0x99F99;
        case 'I': case 'i': return 0x72227;
        case 'J': case 'j': return 0x11196;
        case 'K': case 'k': return 0x9AC99;
        case 'L': case 'l': return 0x8888F;
        case 'M': case 'm': return 0xF9999;
        case 'N': case 'n': return 0xEECEC;
        case 'O': case 'o': return 0x69996;
        case 'P': case 'p': return 0xEE888;
        case 'Q': case 'q': return 0x699B7;
        case 'R': case 'r': return 0xEE9AE;
        case 'S': case 's': return 0x7861E;
        case 'T': case 't': return 0xF2222;
        case 'U': case 'u': return 0x99996;
        case 'V': case 'v': return 0x99952;
        case 'W': case 'w': return 0x999F9;
        case 'X': case 'x': return 0x96369;
        case 'Y': case 'y': return 0x99522;
        case 'Z': case 'z': return 0xF124F;
        case '0':       return 0x69B96;
        case '1':       return 0x32227;
        case '2':       return 0x7178F;
        case '3':       return 0x71617;
        case '4':       return 0x99F11;
        case '5':       return 0xF8717;
        case '6':       return 0x78F97;
        case '7':       return 0xF1244;
        case '8':       return 0x79797;
        case '9':       return 0x79F16;
        case ':':       return 0x02020;
        case '-':       return 0x00F00;
        case '.':       return 0x00020;
        default:        return 0x00000;
    }
}

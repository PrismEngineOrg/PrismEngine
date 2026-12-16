#if PRISM_ENABLE_TTF
#define STB_TRUETYPE_IMPLEMENTATION
#endif
#include "Graphics/Font.h"
#include "FileSystem.h"

void BitmapFont::Draw(IPlatform* /*platform*/, const std::string& /*text*/, Vec2 /*pos*/, float /*scale*/, Color /*color*/, Vec2 /*cameraPos*/) {}

#if PRISM_ENABLE_TTF
TrueTypeFont::TrueTypeFont(IPlatform* platform, const std::string& ttfFilePath, float fontSize)
    : m_Platform(platform) {
    LoadFont(ttfFilePath, fontSize);
}

TrueTypeFont::~TrueTypeFont() {
    if (m_FontTexture) {
        delete m_FontTexture;
    }
    if (m_Platform && m_FontTextureHandle != INVALID_TEXTURE) {
        m_Platform->DestroyTexture(m_FontTextureHandle);
    }
}

bool TrueTypeFont::LoadFont(const std::string& path, float fontSize) {
    if (!FileSystem::ReadFile(path, m_FontBuffer)) {
#if defined(_WIN32)
        std::string fallback = "C:/Windows/Fonts/arial.ttf";
        if (path != fallback) return LoadFont(fallback, fontSize);
#elif defined(__APPLE__)
        std::string fallback = "/Library/Fonts/Arial.ttf";
        if (path != fallback) return LoadFont(fallback, fontSize);
#else
        std::string fallback = "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf";
        if (path != fallback) return LoadFont(fallback, fontSize);
#endif
        return false;
    }

    if (stbtt_InitFont(&m_FontInfo, reinterpret_cast<const unsigned char*>(m_FontBuffer.data()), 0) == 0) {
        return false;
    }

    m_FontSize = fontSize;

    constexpr int bitmapW = 512;
    constexpr int bitmapH = 512;
    std::vector<unsigned char> bitmap(bitmapW * bitmapH);

    m_BakeCharCount = 96;
    m_BakedChars.resize(m_BakeCharCount);

    stbtt_BakeFontBitmap(
        reinterpret_cast<const unsigned char*>(m_FontBuffer.data()),
        0,
        fontSize,
        bitmap.data(),
        bitmapW,
        bitmapH,
        32,
        m_BakeCharCount,
        m_BakedChars.data()
    );

    std::vector<uint8_t> rgba(bitmapW * bitmapH * 4);
    for (int i = 0; i < bitmapW * bitmapH; ++i) {
        uint8_t alpha = bitmap[i];
        rgba[i * 4 + 0] = 255;
        rgba[i * 4 + 1] = 255;
        rgba[i * 4 + 2] = 255;
        rgba[i * 4 + 3] = alpha;
    }

    m_FontTextureHandle = m_Platform->CreateTexture(bitmapW, bitmapH, rgba.data());
    return m_FontTextureHandle != INVALID_TEXTURE;
}

void TrueTypeFont::Draw(IPlatform* platform, const std::string& text, Vec2 pos, float scale, Color color, Vec2 cameraPos) {
    if (m_FontTextureHandle == INVALID_TEXTURE) return;

    int ascent, descent, lineGap;
    stbtt_GetFontVMetrics(&m_FontInfo, &ascent, &descent, &lineGap);
    float scaleFactor = stbtt_ScaleForPixelHeight(&m_FontInfo, m_FontSize);
    float x = pos.x;
    float y = pos.y + ascent * scaleFactor;

    for (char c : text) {
        if (c == '\n') {
            x = pos.x;
            y += (ascent - descent + lineGap) * scaleFactor;
            continue;
        }

        // Substitute unsupported byte values with the baked question mark so
        // a missing glyph remains visible and still advances the text layout.
        const int glyph = (c >= 32 && c < 32 + m_BakeCharCount) ? c : '?';
        {
            stbtt_aligned_quad q;
            stbtt_GetBakedQuad(
                m_BakedChars.data(),
                512, 512,
                glyph - 32,
                &x, &y,
                &q,
                1
            );

            float qW = (q.x1 - q.x0) * scale;
            float qH = (q.y1 - q.y0) * scale;
            float dstX = pos.x + (q.x0 - pos.x) * scale - cameraPos.x;
            float dstY = pos.y + (q.y0 - pos.y) * scale - cameraPos.y;

            platform->DrawQuad(
                m_FontTextureHandle,
                q.s0 * 512.0f, q.t0 * 512.0f, (q.s1 - q.s0) * 512.0f, (q.t1 - q.t0) * 512.0f,
                dstX, dstY,
                qW, qH,
                color
            );
        }
    }
}
#endif

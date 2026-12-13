#pragma once
#include "Texture.h"
#include <memory>

struct Sprite {
    std::shared_ptr<Texture> texture;
    float srcX = 0.0f, srcY = 0.0f;
    float srcW = 0.0f, srcH = 0.0f;
    Color tint = { 255, 255, 255, 255 };

    static Sprite FromTexture(const std::shared_ptr<Texture>& tex, Color tint = { 255, 255, 255, 255 }) {
        return { tex, 0.0f, 0.0f, static_cast<float>(tex->GetWidth()), static_cast<float>(tex->GetHeight()), tint };
    }
};

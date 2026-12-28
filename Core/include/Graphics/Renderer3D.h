#pragma once

#include "Graphics/Renderer2D.h"
#include "Graphics/Transform3D.h"
#include "Scene3D.h"
#include "prism/model/pmd.hpp"
#include <vector>

namespace prism::gfx {

/// Software-rasterized, Z-buffered 3D mesh renderer with directional lighting.
class Renderer3D {
public:
    void Resize(int width, int height);
    void ClearDepth();

    void DrawMesh(Renderer2D& target,
                  const prism::model::Model& model,
                  const Vec3& position,
                  float yawRad,
                  const Vec3& scale,
                  const prism::scene::Camera3D& camera,
                  float cameraYawRad = 0.0f,
                  float cameraPitchRad = 0.0f,
                  const Vec3& lightDir = {0.4f, 0.8f, 0.6f});

private:
    int width_ = 800;
    int height_ = 600;
    std::vector<float> depthBuffer_;
};

} // namespace prism::gfx

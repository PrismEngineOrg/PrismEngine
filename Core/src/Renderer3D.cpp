#include "Graphics/Renderer3D.h"
#include <algorithm>
#include <cmath>
#include <limits>

namespace prism::gfx {

void Renderer3D::Resize(int width, int height) {
    if (width <= 0 || height <= 0) return;
    if (width != width_ || height != height_ || depthBuffer_.empty()) {
        width_ = width;
        height_ = height;
        depthBuffer_.assign(static_cast<size_t>(width_ * height_), std::numeric_limits<float>::infinity());
    }
}

void Renderer3D::ClearDepth() {
    std::fill(depthBuffer_.begin(), depthBuffer_.end(), std::numeric_limits<float>::infinity());
}

void Renderer3D::DrawMesh(Renderer2D& target,
                          const prism::model::Model& model,
                          const Vec3& position,
                          float yawRad,
                          const Vec3& scale,
                          const prism::scene::Camera3D& camera,
                          float cameraYawRad,
                          float cameraPitchRad,
                          const Vec3& lightDir) {
    if (depthBuffer_.empty()) Resize(800, 600);

    float cy = std::cos(yawRad);
    float sy = std::sin(yawRad);
    float lLen = std::sqrt(lightDir.x * lightDir.x + lightDir.y * lightDir.y + lightDir.z * lightDir.z);
    Vec3 lDir = lLen > 1e-5f ? Vec3{lightDir.x / lLen, lightDir.y / lLen, lightDir.z / lLen} : Vec3{0, 1, 0};

    float fovRad = camera.fovDegrees * 3.14159265f / 180.0f;
    float focal = (static_cast<float>(height_) * 0.5f) / std::tan(fovRad * 0.5f);

    for (const auto& mesh : model.meshes) {
        Vec3 baseCol{0.7f, 0.7f, 0.8f};
        if (mesh.materialIndex < model.materials.size()) {
            const auto& m = model.materials[mesh.materialIndex];
            baseCol = {m.baseColor.x, m.baseColor.y, m.baseColor.z};
        }

        for (size_t i = 0; i + 2 < mesh.indices.size(); i += 3) {
            const auto& v0 = mesh.vertices[mesh.indices[i]];
            const auto& v1 = mesh.vertices[mesh.indices[i + 1]];
            const auto& v2 = mesh.vertices[mesh.indices[i + 2]];

            float cCam = std::cos(-cameraYawRad);
            float sCam = std::sin(-cameraYawRad);
            float cPit = std::cos(-cameraPitchRad);
            float sPit = std::sin(-cameraPitchRad);
            auto toWorld = [&](const prism::model::Vec3& p) -> Vec3 {
                float sx = p.x * scale.x;
                float sy_p = p.y * scale.y;
                float sz = p.z * scale.z;
                float rx = sx * cy - sz * sy;
                float rz = sx * sy + sz * cy;
                return {rx + position.x, sy_p + position.y, rz + position.z};
            };

            Vec3 w0 = toWorld(v0.position);
            Vec3 w1 = toWorld(v1.position);
            Vec3 w2 = toWorld(v2.position);

            // World-space face normal for stable lighting (independent of camera rotation)
            Vec3 we1 = w1 - w0;
            Vec3 we2 = w2 - w0;
            Vec3 wn{
                we1.y * we2.z - we1.z * we2.y,
                we1.z * we2.x - we1.x * we2.z,
                we1.x * we2.y - we1.y * we2.x
            };
            float wnLen = std::sqrt(wn.x * wn.x + wn.y * wn.y + wn.z * wn.z);
            if (wnLen < 1e-6f) continue;
            wn = {wn.x / wnLen, wn.y / wnLen, wn.z / wnLen};

            auto toView = [&](const Vec3& w) -> Vec3 {
                float wx = w.x - camera.position.x;
                float wy = w.y - camera.position.y;
                float wz = w.z - camera.position.z;
                float yx = wx * cCam - wz * sCam;
                float yz = wx * sCam + wz * cCam;
                return {yx, wy * cPit - yz * sPit, wy * sPit + yz * cPit};
            };

            Vec3 p0 = toView(w0);
            Vec3 p1 = toView(w1);
            Vec3 p2 = toView(w2);

            // Only discard if all 3 vertices are behind the near plane
            if (p0.z > -camera.nearPlane && p1.z > -camera.nearPlane && p2.z > -camera.nearPlane) {
                continue;
            }
            if (p0.z > -camera.nearPlane) p0.z = -camera.nearPlane;
            if (p1.z > -camera.nearPlane) p1.z = -camera.nearPlane;
            if (p2.z > -camera.nearPlane) p2.z = -camera.nearPlane;

            // View-space backface culling
            Vec3 e1 = p1 - p0;
            Vec3 e2 = p2 - p0;
            Vec3 vn{
                e1.y * e2.z - e1.z * e2.y,
                e1.z * e2.x - e1.x * e2.z,
                e1.x * e2.y - e1.y * e2.x
            };
            if (vn.x * (-p0.x) + vn.y * (-p0.y) + vn.z * (-p0.z) <= 0.0f) continue;

            float ndotl = std::max(0.20f, wn.x * lDir.x + wn.y * lDir.y + wn.z * lDir.z);
            Color col{
                static_cast<uint8_t>(std::clamp(baseCol.x * ndotl * 255.0f, 0.0f, 255.0f)),
                static_cast<uint8_t>(std::clamp(baseCol.y * ndotl * 255.0f, 0.0f, 255.0f)),
                static_cast<uint8_t>(std::clamp(baseCol.z * ndotl * 255.0f, 0.0f, 255.0f)),
                255
            };

            auto proj = [&](const Vec3& p) -> Vec3 {
                float invZ = -1.0f / p.z;
                return {
                    static_cast<float>(width_) * 0.5f + p.x * focal * invZ,
                    static_cast<float>(height_) * 0.5f - p.y * focal * invZ,
                    -p.z
                };
            };

            Vec3 s0 = proj(p0);
            Vec3 s1 = proj(p1);
            Vec3 s2 = proj(p2);

            int minX = std::max(0, static_cast<int>(std::floor(std::min({s0.x, s1.x, s2.x}))));
            int maxX = std::min(width_ - 1, static_cast<int>(std::ceil(std::max({s0.x, s1.x, s2.x}))));
            int minY = std::max(0, static_cast<int>(std::floor(std::min({s0.y, s1.y, s2.y}))));
            int maxY = std::min(height_ - 1, static_cast<int>(std::ceil(std::max({s0.y, s1.y, s2.y}))));

            auto edge = [](const Vec3& a, const Vec3& b, float px, float py) {
                return (px - a.x) * (b.y - a.y) - (py - a.y) * (b.x - a.x);
            };
            float area = edge(s0, s1, s2.x, s2.y);
            if (std::abs(area) < 1e-4f) continue;

            // Adaptive block size: 4x4 for huge close-up triangles, 2x2 otherwise
            int step = ((maxX - minX) * (maxY - minY) > (width_ * height_ / 4)) ? 4 : 2;
            float fStep = static_cast<float>(step);
            for (int y = minY; y <= maxY; y += step) {
                for (int x = minX; x <= maxX; x += step) {
                    float px = static_cast<float>(x) + 0.5f;
                    float py = static_cast<float>(y) + 0.5f;
                    float w0 = edge(s1, s2, px, py) / area;
                    float w1 = edge(s2, s0, px, py) / area;
                    float w2 = edge(s0, s1, px, py) / area;
                    if (w0 >= 0.0f && w1 >= 0.0f && w2 >= 0.0f) {
                        float z = w0 * s0.z + w1 * s1.z + w2 * s2.z;
                        size_t idx = static_cast<size_t>(y * width_ + x);
                        if (z < depthBuffer_[idx]) {
                            depthBuffer_[idx] = z;
                            target.DrawRect({static_cast<float>(x), static_cast<float>(y)}, {fStep, fStep}, col);
                        }
                    }
                }
            }
        }
    }
}

} // namespace prism::gfx

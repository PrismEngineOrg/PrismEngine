#pragma once

#include <array>
#include <cmath>

namespace prism::gfx {

struct Vec3 {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;

    Vec3 operator+(const Vec3& o) const noexcept { return {x + o.x, y + o.y, z + o.z}; }
    Vec3 operator-(const Vec3& o) const noexcept { return {x - o.x, y - o.y, z - o.z}; }
    Vec3 operator*(float s) const noexcept { return {x * s, y * s, z * s}; }
};

struct Quat {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    float w = 1.0f;
};

struct Mat4 {
    std::array<float, 16> m{
        1, 0, 0, 0,
        0, 1, 0, 0,
        0, 0, 1, 0,
        0, 0, 0, 1
    };

    static Mat4 Identity() noexcept { return Mat4{}; }

    static Mat4 Perspective(float fovRad, float aspect, float nearZ, float farZ) noexcept {
        Mat4 res{};
        res.m.fill(0.0f);
        float tanHalf = std::tan(fovRad * 0.5f);
        res.m[0] = 1.0f / (aspect * tanHalf);
        res.m[5] = 1.0f / tanHalf;
        res.m[10] = -(farZ + nearZ) / (farZ - nearZ);
        res.m[11] = -1.0f;
        res.m[14] = -(2.0f * farZ * nearZ) / (farZ - nearZ);
        return res;
    }
};

} // namespace prism::gfx

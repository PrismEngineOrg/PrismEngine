#pragma once

#include "prism/core/binary.hpp"
#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace prism::model {

constexpr uint32_t kPmdMagic = 0x00444D50U; // "PMD\0"
constexpr uint16_t kPmdVersion = 1;

struct Vec2 { float x = 0.0f, y = 0.0f; };
struct Vec3 { float x = 0.0f, y = 0.0f, z = 0.0f; };
struct Quat { float x = 0.0f, y = 0.0f, z = 0.0f, w = 1.0f; };

struct Vertex {
    Vec3 position;
    Vec3 normal{0.0f, 1.0f, 0.0f};
    Vec2 uv;
    std::array<uint16_t, 4> boneIndices{0, 0, 0, 0};
    std::array<float, 4> boneWeights{1.0f, 0.0f, 0.0f, 0.0f};
};

struct Material {
    std::string name = "Default";
    Vec3 baseColor{1.0f, 1.0f, 1.0f};
    float alpha = 1.0f;
    float metallic = 0.0f;
    float roughness = 0.8f;
    std::string diffuseTexture;
};

struct Bone {
    std::string name;
    int32_t parentIndex = -1;
    Vec3 localPos{0.0f, 0.0f, 0.0f};
    Quat localRot{0.0f, 0.0f, 0.0f, 1.0f};
    Vec3 localScale{1.0f, 1.0f, 1.0f};
};

struct Mesh {
    std::string name = "Mesh";
    uint32_t materialIndex = 0;
    std::vector<Vertex> vertices;
    std::vector<uint32_t> indices;
};

struct Model {
    std::vector<Material> materials;
    std::vector<Bone> bones;
    std::vector<Mesh> meshes;

    /// Programmatic builder helpers
    uint32_t AddMaterial(Material mat) {
        materials.push_back(std::move(mat));
        return static_cast<uint32_t>(materials.size() - 1);
    }

    uint32_t AddBone(Bone bone) {
        bones.push_back(std::move(bone));
        return static_cast<uint32_t>(bones.size() - 1);
    }

    uint32_t AddMesh(Mesh mesh) {
        meshes.push_back(std::move(mesh));
        return static_cast<uint32_t>(meshes.size() - 1);
    }
};

/// Serializes a Model to `.pmd` binary format.
Result<std::vector<std::byte>> WritePmd(const Model& model);
Result<void> WritePmdFile(std::string_view path, const Model& model);

/// Deserializes a `.pmd` binary buffer or file.
Result<Model> ReadPmd(std::span<const std::byte> data);
Result<Model> ReadPmdFile(std::string_view path);

/// Imports a Wavefront `.obj` file into a `Model`.
Result<Model> ImportObj(std::string_view objSource, std::string_view defaultName = "ObjMesh");
Result<Model> ImportObjFile(std::string_view path);

} // namespace prism::model

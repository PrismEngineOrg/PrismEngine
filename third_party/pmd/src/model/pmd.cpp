#include "prism/model/pmd.hpp"
#include <fstream>

namespace prism::model {

Result<std::vector<std::byte>> WritePmd(const Model& model) {
    core::BinaryWriter payload;

    // Materials
    payload.WriteU32(static_cast<uint32_t>(model.materials.size()));
    for (const auto& m : model.materials) {
        payload.WriteString(m.name);
        payload.WriteF32(m.baseColor.x);
        payload.WriteF32(m.baseColor.y);
        payload.WriteF32(m.baseColor.z);
        payload.WriteF32(m.alpha);
        payload.WriteF32(m.metallic);
        payload.WriteF32(m.roughness);
        payload.WriteString(m.diffuseTexture);
    }

    // Bones
    payload.WriteU32(static_cast<uint32_t>(model.bones.size()));
    for (const auto& b : model.bones) {
        payload.WriteString(b.name);
        payload.WriteU32(static_cast<uint32_t>(b.parentIndex));
        payload.WriteF32(b.localPos.x);
        payload.WriteF32(b.localPos.y);
        payload.WriteF32(b.localPos.z);
        payload.WriteF32(b.localRot.x);
        payload.WriteF32(b.localRot.y);
        payload.WriteF32(b.localRot.z);
        payload.WriteF32(b.localRot.w);
        payload.WriteF32(b.localScale.x);
        payload.WriteF32(b.localScale.y);
        payload.WriteF32(b.localScale.z);
    }

    // Meshes
    payload.WriteU32(static_cast<uint32_t>(model.meshes.size()));
    for (const auto& mesh : model.meshes) {
        payload.WriteString(mesh.name);
        payload.WriteU32(mesh.materialIndex);

        payload.WriteU32(static_cast<uint32_t>(mesh.vertices.size()));
        for (const auto& v : mesh.vertices) {
            payload.WriteF32(v.position.x);
            payload.WriteF32(v.position.y);
            payload.WriteF32(v.position.z);
            payload.WriteF32(v.normal.x);
            payload.WriteF32(v.normal.y);
            payload.WriteF32(v.normal.z);
            payload.WriteF32(v.uv.x);
            payload.WriteF32(v.uv.y);
            for (uint16_t bi : v.boneIndices) payload.WriteU16(bi);
            for (float bw : v.boneWeights) payload.WriteF32(bw);
        }

        payload.WriteU32(static_cast<uint32_t>(mesh.indices.size()));
        for (uint32_t idx : mesh.indices) {
            payload.WriteU32(idx);
        }
    }

    uint32_t crc = core::Crc32(payload.Data());

    core::BinaryWriter out;
    out.WriteU32(kPmdMagic);
    out.WriteU16(kPmdVersion);
    out.WriteU16(0); // flags
    out.WriteU32(crc);
    out.WriteBytes(payload.Data());
    return out.Take();
}

Result<void> WritePmdFile(std::string_view path, const Model& model) {
    auto bytes = WritePmd(model);
    if (!bytes) return std::unexpected(bytes.error());
    std::ofstream ofs{std::string(path), std::ios::binary};
    if (!ofs) return std::unexpected(Error{"Failed to open .pmd output: " + std::string(path)});
    ofs.write(reinterpret_cast<const char*>(bytes->data()), static_cast<std::streamsize>(bytes->size()));
    if (!ofs) return std::unexpected(Error{"Failed to write .pmd output: " + std::string(path)});
    return {};
}

Result<Model> ReadPmd(std::span<const std::byte> data) {
    if (data.size() < 12) {
        return std::unexpected(Error{"Buffer too small to be a .pmd model"});
    }
    core::BinaryReader r(data);
    auto magic = r.ReadU32(); if (!magic) return std::unexpected(magic.error());
    if (*magic != kPmdMagic) return std::unexpected(Error{"Invalid .pmd magic"});

    auto version = r.ReadU16(); if (!version) return std::unexpected(version.error());
    if (*version != kPmdVersion) return std::unexpected(Error{"Unsupported .pmd version"});

    auto flags = r.ReadU16(); if (!flags) return std::unexpected(flags.error());
    (void)flags;
    auto expectedCrc = r.ReadU32(); if (!expectedCrc) return std::unexpected(expectedCrc.error());

    if (core::Crc32(data.subspan(12)) != *expectedCrc) {
        return std::unexpected(Error{".pmd CRC32 mismatch"});
    }

    Model model;

    auto matCount = r.ReadU32(); if (!matCount) return std::unexpected(matCount.error());
    model.materials.resize(*matCount);
    for (uint32_t i = 0; i < *matCount; ++i) {
        auto& m = model.materials[i];
        auto name = r.ReadString(); if (!name) return std::unexpected(name.error());
        m.name = std::string(*name);
        auto cx = r.ReadF32(); if (!cx) return std::unexpected(cx.error());
        auto cy = r.ReadF32(); if (!cy) return std::unexpected(cy.error());
        auto cz = r.ReadF32(); if (!cz) return std::unexpected(cz.error());
        auto a = r.ReadF32(); if (!a) return std::unexpected(a.error());
        auto met = r.ReadF32(); if (!met) return std::unexpected(met.error());
        auto rgh = r.ReadF32(); if (!rgh) return std::unexpected(rgh.error());
        auto tex = r.ReadString(); if (!tex) return std::unexpected(tex.error());
        m.baseColor = {*cx, *cy, *cz};
        m.alpha = *a;
        m.metallic = *met;
        m.roughness = *rgh;
        m.diffuseTexture = std::string(*tex);
    }

    auto boneCount = r.ReadU32(); if (!boneCount) return std::unexpected(boneCount.error());
    model.bones.resize(*boneCount);
    for (uint32_t i = 0; i < *boneCount; ++i) {
        auto& b = model.bones[i];
        auto name = r.ReadString(); if (!name) return std::unexpected(name.error());
        auto parent = r.ReadU32(); if (!parent) return std::unexpected(parent.error());
        auto px = r.ReadF32(); if (!px) return std::unexpected(px.error());
        auto py = r.ReadF32(); if (!py) return std::unexpected(py.error());
        auto pz = r.ReadF32(); if (!pz) return std::unexpected(pz.error());
        auto rx = r.ReadF32(); if (!rx) return std::unexpected(rx.error());
        auto ry = r.ReadF32(); if (!ry) return std::unexpected(ry.error());
        auto rz = r.ReadF32(); if (!rz) return std::unexpected(rz.error());
        auto rw = r.ReadF32(); if (!rw) return std::unexpected(rw.error());
        auto sx = r.ReadF32(); if (!sx) return std::unexpected(sx.error());
        auto sy = r.ReadF32(); if (!sy) return std::unexpected(sy.error());
        auto sz = r.ReadF32(); if (!sz) return std::unexpected(sz.error());
        b.name = std::string(*name);
        b.parentIndex = static_cast<int32_t>(*parent);
        b.localPos = {*px, *py, *pz};
        b.localRot = {*rx, *ry, *rz, *rw};
        b.localScale = {*sx, *sy, *sz};
    }

    auto meshCount = r.ReadU32(); if (!meshCount) return std::unexpected(meshCount.error());
    model.meshes.resize(*meshCount);
    for (uint32_t i = 0; i < *meshCount; ++i) {
        auto& mesh = model.meshes[i];
        auto name = r.ReadString(); if (!name) return std::unexpected(name.error());
        auto matIdx = r.ReadU32(); if (!matIdx) return std::unexpected(matIdx.error());
        mesh.name = std::string(*name);
        mesh.materialIndex = *matIdx;

        auto vCount = r.ReadU32(); if (!vCount) return std::unexpected(vCount.error());
        mesh.vertices.resize(*vCount);
        for (uint32_t vi = 0; vi < *vCount; ++vi) {
            auto& v = mesh.vertices[vi];
            auto px = r.ReadF32(); if (!px) return std::unexpected(px.error());
            auto py = r.ReadF32(); if (!py) return std::unexpected(py.error());
            auto pz = r.ReadF32(); if (!pz) return std::unexpected(pz.error());
            auto nx = r.ReadF32(); if (!nx) return std::unexpected(nx.error());
            auto ny = r.ReadF32(); if (!ny) return std::unexpected(ny.error());
            auto nz = r.ReadF32(); if (!nz) return std::unexpected(nz.error());
            auto u = r.ReadF32(); if (!u) return std::unexpected(u.error());
            auto w = r.ReadF32(); if (!w) return std::unexpected(w.error());
            v.position = {*px, *py, *pz};
            v.normal = {*nx, *ny, *nz};
            v.uv = {*u, *w};
            for (int k = 0; k < 4; ++k) {
                auto bi = r.ReadU16(); if (!bi) return std::unexpected(bi.error());
                v.boneIndices[k] = *bi;
            }
            for (int k = 0; k < 4; ++k) {
                auto bw = r.ReadF32(); if (!bw) return std::unexpected(bw.error());
                v.boneWeights[k] = *bw;
            }
        }

        auto iCount = r.ReadU32(); if (!iCount) return std::unexpected(iCount.error());
        mesh.indices.resize(*iCount);
        for (uint32_t ii = 0; ii < *iCount; ++ii) {
            auto idx = r.ReadU32(); if (!idx) return std::unexpected(idx.error());
            mesh.indices[ii] = *idx;
        }
    }

    return model;
}

Result<Model> ReadPmdFile(std::string_view path) {
    std::ifstream ifs{std::string(path), std::ios::binary | std::ios::ate};
    if (!ifs) return std::unexpected(Error{"Failed to open .pmd file: " + std::string(path)});
    auto sz = ifs.tellg();
    ifs.seekg(0, std::ios::beg);
    std::vector<std::byte> buf(static_cast<size_t>(sz));
    if (!ifs.read(reinterpret_cast<char*>(buf.data()), sz)) {
        return std::unexpected(Error{"Failed to read .pmd file: " + std::string(path)});
    }
    return ReadPmd(buf);
}

} // namespace prism::model

#include "prism/anim/pac.hpp"
#include <fstream>
#include <unordered_map>

namespace prism::anim {

namespace {

void WriteValue(core::BinaryWriter& w, const Value& v) {
    w.WriteU8(static_cast<uint8_t>(GetValueType(v)));
    std::visit([&](const auto& val) {
        using T = std::decay_t<decltype(val)>;
        if constexpr (std::is_same_v<T, std::monostate>) {
        } else if constexpr (std::is_same_v<T, bool>) {
            w.WriteU8(val ? 1 : 0);
        } else if constexpr (std::is_same_v<T, int64_t>) {
            w.WriteI64(val);
        } else if constexpr (std::is_same_v<T, double>) {
            w.WriteF64(val);
        } else if constexpr (std::is_same_v<T, Vec2>) {
            w.WriteF32(val.x);
            w.WriteF32(val.y);
        } else if constexpr (std::is_same_v<T, Vec3>) {
            w.WriteF32(val.x);
            w.WriteF32(val.y);
            w.WriteF32(val.z);
        } else if constexpr (std::is_same_v<T, Quat>) {
            w.WriteF32(val.x);
            w.WriteF32(val.y);
            w.WriteF32(val.z);
            w.WriteF32(val.w);
        } else if constexpr (std::is_same_v<T, StringId>) {
            w.WriteU32(val.index);
        }
    }, v);
}

std::vector<std::byte> SerializeAnim(const CompiledAnim& anim) {
    core::BinaryWriter w;
    w.WriteString(anim.name);
    w.WriteU32(anim.fps);

    w.WriteU32(static_cast<uint32_t>(anim.paramTypes.size()));
    for (TypeId t : anim.paramTypes) {
        w.WriteU16(static_cast<uint16_t>(t));
    }

    w.WriteU32(static_cast<uint32_t>(anim.stringTable.size()));
    for (const auto& s : anim.stringTable) {
        w.WriteString(s);
    }

    w.WriteU32(static_cast<uint32_t>(anim.instructions.size()));
    for (const auto& instr : anim.instructions) {
        w.WriteU8(static_cast<uint8_t>(instr.op));
        w.WriteU8(instr.flags);
        w.WriteU16(instr.slot);
        w.WriteU16(instr.propOrType);
        w.WriteU16(instr.easing);
        w.WriteU32(instr.strIndex);
        w.WriteU32(instr.auxIndex);
        w.WriteF32(instr.durationSec);
        WriteValue(w, instr.fromValue);
        WriteValue(w, instr.toValue);
    }
    return w.Take();
}

std::vector<std::string> SplitPath(std::string_view path) {
    std::vector<std::string> parts;
    size_t start = 0;
    while (start < path.size()) {
        size_t end = path.find_first_of("./", start);
        if (end == std::string_view::npos) {
            if (start < path.size()) parts.emplace_back(path.substr(start));
            break;
        }
        if (end > start) parts.emplace_back(path.substr(start, end - start));
        start = end + 1;
    }
    return parts;
}

} // namespace

Result<std::vector<std::byte>> WritePacBundle(std::span<const PacEntryInput> entries) {
    struct DirBuild {
        uint32_t parentIndex = 0xFFFFFFFFU;
        std::string name;
        std::unordered_map<std::string, uint32_t> childMap;
        std::vector<uint32_t> childDirs;
        std::vector<uint32_t> entryIndices;
    };

    std::vector<DirBuild> dirs;
    dirs.push_back(DirBuild{0xFFFFFFFFU, "", {}, {}, {}}); // root dir = 0

    struct EncodedEntry {
        uint32_t parentDirIndex = 0;
        std::string name;
        core::CompressionCodec codec;
        uint32_t uncompressedSize = 0;
        std::vector<std::byte> payload;
    };
    std::vector<EncodedEntry> encoded;
    encoded.reserve(entries.size());

    for (const auto& entry : entries) {
        auto parts = SplitPath(entry.path);
        if (parts.empty()) {
            return std::unexpected(Error{"Empty entry path in .pac bundle"});
        }
        uint32_t curDir = 0;
        for (size_t i = 0; i + 1 < parts.size(); ++i) {
            auto it = dirs[curDir].childMap.find(parts[i]);
            if (it == dirs[curDir].childMap.end()) {
                uint32_t newIdx = static_cast<uint32_t>(dirs.size());
                dirs[curDir].childMap[parts[i]] = newIdx;
                dirs[curDir].childDirs.push_back(newIdx);
                dirs.push_back(DirBuild{curDir, parts[i], {}, {}, {}});
                curDir = newIdx;
            } else {
                curDir = it->second;
            }
        }

        auto raw = SerializeAnim(entry.anim);
        auto comp = core::Compress(raw, entry.codec);
        if (!comp) return std::unexpected(comp.error());

        uint32_t entryIdx = static_cast<uint32_t>(encoded.size());
        dirs[curDir].entryIndices.push_back(entryIdx);
        encoded.push_back({curDir, parts.back(), entry.codec,
                           static_cast<uint32_t>(raw.size()), std::move(*comp)});
    }

    // Build payload (everything after 16-byte header)
    core::BinaryWriter payload;
    payload.WriteU32(static_cast<uint32_t>(dirs.size()));
    for (const auto& d : dirs) {
        payload.WriteU32(d.parentIndex);
        payload.WriteString(d.name);
        payload.WriteU32(static_cast<uint32_t>(d.childDirs.size()));
        for (uint32_t c : d.childDirs) payload.WriteU32(c);
        payload.WriteU32(static_cast<uint32_t>(d.entryIndices.size()));
        for (uint32_t e : d.entryIndices) payload.WriteU32(e);
    }

    payload.WriteU32(static_cast<uint32_t>(encoded.size()));
    size_t entryTableStart = payload.Size();
    // Reserve space for entry records (we'll patch dataOffset after writing blobs)
    std::vector<size_t> offsetPatchPositions;
    for (const auto& e : encoded) {
        payload.WriteU32(e.parentDirIndex);
        payload.WriteString(e.name);
        payload.WriteU8(static_cast<uint8_t>(e.codec));
        payload.WriteU32(e.uncompressedSize);
        payload.WriteU32(static_cast<uint32_t>(e.payload.size()));
        offsetPatchPositions.push_back(payload.Size());
        payload.WriteU32(0); // placeholder for dataOffset (relative to start of file)
    }
    (void)entryTableStart;

    constexpr size_t kHeaderSize = 16;
    for (size_t i = 0; i < encoded.size(); ++i) {
        uint32_t fileOffset = static_cast<uint32_t>(kHeaderSize + payload.Size());
        payload.PatchU32(offsetPatchPositions[i], fileOffset);
        payload.WriteBytes(encoded[i].payload);
    }

    uint32_t crc = core::Crc32(payload.Data());

    core::BinaryWriter out;
    out.WriteU32(kPacMagic);
    out.WriteU16(kPacVersion);
    out.WriteU16(0); // flags
    out.WriteU32(static_cast<uint32_t>(encoded.size()));
    out.WriteU32(crc);
    out.WriteBytes(payload.Data());
    return out.Take();
}

Result<void> WritePacFile(std::string_view filePath, std::span<const PacEntryInput> entries) {
    auto bytes = WritePacBundle(entries);
    if (!bytes) return std::unexpected(bytes.error());
    std::ofstream ofs{std::string(filePath), std::ios::binary};
    if (!ofs) return std::unexpected(Error{"Failed to open output file: " + std::string(filePath)});
    ofs.write(reinterpret_cast<const char*>(bytes->data()), static_cast<std::streamsize>(bytes->size()));
    if (!ofs) return std::unexpected(Error{"Failed to write output file: " + std::string(filePath)});
    return {};
}

} // namespace prism::anim

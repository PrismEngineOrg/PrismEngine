#pragma once

#include "prism/anim/bytecode.hpp"
#include "prism/core/binary.hpp"
#include "prism/core/compression.hpp"
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace prism::anim {

constexpr uint32_t kPacMagic = 0x00434150U; // "PAC\0" little-endian
constexpr uint16_t kPacVersion = 1;

struct PacEntryInput {
    std::string path; // e.g. "Character1.Walking" or "Character1/Walking"
    CompiledAnim anim;
    core::CompressionCodec codec = core::CompressionCodec::Raw;
};

/// Writes a `.pac` binary bundle from compiled animations.
Result<std::vector<std::byte>> WritePacBundle(std::span<const PacEntryInput> entries);

/// Writes a `.pac` binary bundle to disk.
Result<void> WritePacFile(std::string_view filePath, std::span<const PacEntryInput> entries);

/// Read-only `.pac` bundle supporting memory-mapped/embedded spans and lazy decompression.
class PacBundle {
public:
    static Result<PacBundle> OpenMemory(std::span<const std::byte> data);
    static Result<PacBundle> OpenFile(std::string_view filePath);

    /// Resolves a dot- or slash-separated path (e.g. "Character1.Walking" == "Character1/Walking").
    Result<CompiledAnim> Resolve(std::string_view path) const;

    size_t EntryCount() const noexcept { return entries_.size(); }

private:
    struct DirNode {
        uint32_t parentIndex = 0xFFFFFFFFU;
        std::string name;
        std::vector<uint32_t> childDirs;
        std::vector<uint32_t> entries;
    };

    struct EntryRecord {
        uint32_t parentDirIndex = 0;
        std::string name;
        core::CompressionCodec codec = core::CompressionCodec::Raw;
        uint32_t uncompressedSize = 0;
        uint32_t compressedSize = 0;
        uint32_t dataOffset = 0;
    };

    std::vector<std::byte> ownedStorage_;
    std::span<const std::byte> data_;
    std::vector<DirNode> dirs_;
    std::vector<EntryRecord> entries_;
};

} // namespace prism::anim

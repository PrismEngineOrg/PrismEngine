#pragma once

#include "prism/core/binary.hpp"
#include "prism/core/compression.hpp"
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace prism::archive {

constexpr uint32_t kPaaMagic = 0x00414150U; // "PAA\0"
constexpr uint16_t kPaaVersion = 1;

struct PaaEntryInput {
    std::string virtualPath;
    std::vector<std::byte> data;
    core::CompressionCodec codec = core::CompressionCodec::Lz;
};

/// Returns true if the file extension represents already-compressed media (skip compression).
bool ShouldSkipCompression(std::string_view path) noexcept;

/// Writes a `.paa` asset archive to a byte buffer with the specified data alignment (16 or 64).
Result<std::vector<std::byte>> WritePaaArchive(std::span<const PaaEntryInput> entries,
                                               uint32_t alignment = 16);

/// Writes a `.paa` asset archive to disk.
Result<void> WritePaaFile(std::string_view filePath,
                          std::span<const PaaEntryInput> entries,
                          uint32_t alignment = 16);

/// Read-only `.paa` asset archive.
class PaaArchive {
public:
    static Result<PaaArchive> OpenMemory(std::span<const std::byte> data);
    static Result<PaaArchive> OpenFile(std::string_view filePath);

    bool Contains(std::string_view virtualPath) const noexcept;
    Result<std::vector<std::byte>> ReadAsset(std::string_view virtualPath) const;

    size_t EntryCount() const noexcept { return entries_.size(); }
    uint32_t Alignment() const noexcept { return alignment_; }

    /// Returns the raw data offset of an entry (for alignment verification).
    Result<uint32_t> GetEntryOffset(std::string_view virtualPath) const;

private:
    struct TocEntry {
        std::string path;
        uint64_t pathHash = 0;
        core::CompressionCodec codec = core::CompressionCodec::Raw;
        uint32_t uncompressedSize = 0;
        uint32_t compressedSize = 0;
        uint32_t dataOffset = 0;
    };

    std::vector<std::byte> ownedStorage_;
    std::span<const std::byte> data_;
    uint32_t alignment_ = 16;
    std::vector<TocEntry> entries_;
};

/// Virtual filesystem mounting multiple `.paa` archives with override priority.
class PaaVfs {
public:
    void Mount(std::shared_ptr<const PaaArchive> archive, int32_t priority);
    Result<std::vector<std::byte>> ReadAsset(std::string_view virtualPath) const;

private:
    struct MountPoint {
        std::shared_ptr<const PaaArchive> archive;
        int32_t priority = 0;
    };
    std::vector<MountPoint> mounts_;
};

} // namespace prism::archive

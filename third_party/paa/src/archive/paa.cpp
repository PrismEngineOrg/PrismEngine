#include "prism/archive/paa.hpp"
#include <algorithm>
#include <cctype>
#include <fstream>

namespace prism::archive {

bool ShouldSkipCompression(std::string_view path) noexcept {
    auto dot = path.rfind('.');
    if (dot == std::string_view::npos) return false;
    std::string ext;
    for (char c : path.substr(dot)) {
        ext.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
    }
    return ext == ".ogg" || ext == ".bc7" || ext == ".png" ||
           ext == ".jpg" || ext == ".jpeg" || ext == ".mp3" || ext == ".webp";
}

Result<std::vector<std::byte>> WritePaaArchive(std::span<const PaaEntryInput> entries,
                                               uint32_t alignment) {
    if (alignment == 0) alignment = 16;

    struct Encoded {
        std::string path;
        uint64_t hash;
        core::CompressionCodec codec;
        uint32_t uncompSize;
        std::vector<std::byte> payload;
    };

    std::vector<Encoded> encoded;
    encoded.reserve(entries.size());

    for (const auto& e : entries) {
        core::CompressionCodec codec = ShouldSkipCompression(e.virtualPath)
                                           ? core::CompressionCodec::Raw
                                           : e.codec;
        auto comp = core::Compress(e.data, codec);
        if (!comp) return std::unexpected(comp.error());
        // If compressed is not smaller, store raw
        if (codec != core::CompressionCodec::Raw && comp->size() >= e.data.size()) {
            codec = core::CompressionCodec::Raw;
            *comp = e.data;
        }
        encoded.push_back({
            e.virtualPath,
            core::HashFnv1a64(e.virtualPath),
            codec,
            static_cast<uint32_t>(e.data.size()),
            std::move(*comp)
        });
    }

    constexpr size_t kHeaderSize = 20;
    core::BinaryWriter payload;
    payload.WriteU32(static_cast<uint32_t>(encoded.size()));

    std::vector<size_t> offsetPatchPositions;
    offsetPatchPositions.reserve(encoded.size());

    for (const auto& e : encoded) {
        payload.WriteString(e.path);
        payload.WriteU64(e.hash);
        payload.WriteU8(static_cast<uint8_t>(e.codec));
        payload.WriteU32(e.uncompSize);
        payload.WriteU32(static_cast<uint32_t>(e.payload.size()));
        offsetPatchPositions.push_back(payload.Size());
        payload.WriteU32(0); // placeholder
    }

    for (size_t i = 0; i < encoded.size(); ++i) {
        // Align relative to start of file (kHeaderSize + payload.Size())
        size_t curFilePos = kHeaderSize + payload.Size();
        size_t rem = curFilePos % alignment;
        if (rem != 0) {
            size_t pad = alignment - rem;
            for (size_t p = 0; p < pad; ++p) payload.WriteU8(0);
        }
        uint32_t fileOffset = static_cast<uint32_t>(kHeaderSize + payload.Size());
        payload.PatchU32(offsetPatchPositions[i], fileOffset);
        payload.WriteBytes(encoded[i].payload);
    }

    uint32_t crc = core::Crc32(payload.Data());

    core::BinaryWriter out;
    out.WriteU32(kPaaMagic);
    out.WriteU16(kPaaVersion);
    out.WriteU16(0); // flags
    out.WriteU32(alignment);
    out.WriteU32(static_cast<uint32_t>(encoded.size()));
    out.WriteU32(crc);
    out.WriteBytes(payload.Data());
    return out.Take();
}

Result<void> WritePaaFile(std::string_view filePath,
                          std::span<const PaaEntryInput> entries,
                          uint32_t alignment) {
    auto bytes = WritePaaArchive(entries, alignment);
    if (!bytes) return std::unexpected(bytes.error());
    std::ofstream ofs{std::string(filePath), std::ios::binary};
    if (!ofs) return std::unexpected(Error{"Failed to open .paa output: " + std::string(filePath)});
    ofs.write(reinterpret_cast<const char*>(bytes->data()), static_cast<std::streamsize>(bytes->size()));
    if (!ofs) return std::unexpected(Error{"Failed to write .paa output: " + std::string(filePath)});
    return {};
}

Result<PaaArchive> PaaArchive::OpenMemory(std::span<const std::byte> data) {
    if (data.size() < 20) {
        return std::unexpected(Error{"Buffer too small to be a .paa archive"});
    }
    core::BinaryReader r(data);
    auto magic = r.ReadU32(); if (!magic) return std::unexpected(magic.error());
    if (*magic != kPaaMagic) return std::unexpected(Error{"Invalid .paa magic"});

    auto version = r.ReadU16(); if (!version) return std::unexpected(version.error());
    if (*version != kPaaVersion) return std::unexpected(Error{"Unsupported .paa version"});

    auto flags = r.ReadU16(); if (!flags) return std::unexpected(flags.error());
    (void)flags;
    auto alignment = r.ReadU32(); if (!alignment) return std::unexpected(alignment.error());
    auto entryCountHdr = r.ReadU32(); if (!entryCountHdr) return std::unexpected(entryCountHdr.error());
    (void)entryCountHdr;
    auto expectedCrc = r.ReadU32(); if (!expectedCrc) return std::unexpected(expectedCrc.error());

    uint32_t actualCrc = core::Crc32(data.subspan(20));
    if (actualCrc != *expectedCrc) {
        return std::unexpected(Error{".paa CRC32 mismatch"});
    }

    PaaArchive archive;
    archive.data_ = data;
    archive.alignment_ = *alignment;

    auto count = r.ReadU32(); if (!count) return std::unexpected(count.error());
    archive.entries_.reserve(*count);
    for (uint32_t i = 0; i < *count; ++i) {
        auto path = r.ReadString(); if (!path) return std::unexpected(path.error());
        auto hash = r.ReadU64(); if (!hash) return std::unexpected(hash.error());
        auto codec = r.ReadU8(); if (!codec) return std::unexpected(codec.error());
        auto uncomp = r.ReadU32(); if (!uncomp) return std::unexpected(uncomp.error());
        auto comp = r.ReadU32(); if (!comp) return std::unexpected(comp.error());
        auto offset = r.ReadU32(); if (!offset) return std::unexpected(offset.error());
        archive.entries_.push_back({
            std::string(*path),
            *hash,
            static_cast<core::CompressionCodec>(*codec),
            *uncomp,
            *comp,
            *offset
        });
    }

    return archive;
}

Result<PaaArchive> PaaArchive::OpenFile(std::string_view filePath) {
    std::ifstream ifs{std::string(filePath), std::ios::binary | std::ios::ate};
    if (!ifs) {
        return std::unexpected(Error{"Failed to open .paa file: " + std::string(filePath)});
    }
    auto size = ifs.tellg();
    ifs.seekg(0, std::ios::beg);
    std::vector<std::byte> storage(static_cast<size_t>(size));
    if (!ifs.read(reinterpret_cast<char*>(storage.data()), size)) {
        return std::unexpected(Error{"Failed to read .paa file: " + std::string(filePath)});
    }
    auto res = OpenMemory(storage);
    if (!res) return std::unexpected(res.error());
    res->ownedStorage_ = std::move(storage);
    res->data_ = res->ownedStorage_;
    return res;
}

bool PaaArchive::Contains(std::string_view virtualPath) const noexcept {
    uint64_t h = core::HashFnv1a64(virtualPath);
    for (const auto& e : entries_) {
        if (e.pathHash == h && e.path == virtualPath) return true;
    }
    return false;
}

Result<std::vector<std::byte>> PaaArchive::ReadAsset(std::string_view virtualPath) const {
    uint64_t h = core::HashFnv1a64(virtualPath);
    for (const auto& e : entries_) {
        if (e.pathHash == h && e.path == virtualPath) {
            if (e.dataOffset + e.compressedSize > data_.size()) {
                return std::unexpected(Error{".paa asset payload out of bounds"});
            }
            auto payload = data_.subspan(e.dataOffset, e.compressedSize);
            return core::Decompress(payload, e.uncompressedSize, e.codec);
        }
    }
    return std::unexpected(Error{"Asset not found in .paa: " + std::string(virtualPath)});
}

Result<uint32_t> PaaArchive::GetEntryOffset(std::string_view virtualPath) const {
    uint64_t h = core::HashFnv1a64(virtualPath);
    for (const auto& e : entries_) {
        if (e.pathHash == h && e.path == virtualPath) return e.dataOffset;
    }
    return std::unexpected(Error{"Asset not found in .paa: " + std::string(virtualPath)});
}

void PaaVfs::Mount(std::shared_ptr<const PaaArchive> archive, int32_t priority) {
    mounts_.push_back({std::move(archive), priority});
    std::stable_sort(mounts_.begin(), mounts_.end(), [](const MountPoint& a, const MountPoint& b) {
        return a.priority > b.priority; // Highest priority first
    });
}

Result<std::vector<std::byte>> PaaVfs::ReadAsset(std::string_view virtualPath) const {
    for (const auto& m : mounts_) {
        if (m.archive && m.archive->Contains(virtualPath)) {
            return m.archive->ReadAsset(virtualPath);
        }
    }
    return std::unexpected(Error{"Asset not found in VFS: " + std::string(virtualPath)});
}

} // namespace prism::archive

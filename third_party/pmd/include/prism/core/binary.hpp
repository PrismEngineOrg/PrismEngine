#pragma once

#include <cstdint>
#include <cstring>
#include <expected>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace prism {

/// Error type returned by parsing, compilation, and archive operations.
struct Error {
    std::string message;
    uint32_t line = 0;
    uint32_t column = 0;

    std::string Format() const {
        if (line > 0) {
            return std::to_string(line) + ":" + std::to_string(column) + ": " + message;
        }
        return message;
    }
};

template <typename T>
using Result = std::expected<T, Error>;

namespace core {

/// FNV-1a 64-bit hash for deterministic string IDs.
constexpr uint64_t HashFnv1a64(std::string_view str) noexcept {
    uint64_t hash = 14695981039346656037ULL;
    for (unsigned char c : str) {
        hash ^= c;
        hash *= 1099511628211ULL;
    }
    return hash;
}

/// FNV-1a 32-bit hash for compact IDs.
constexpr uint32_t HashFnv1a32(std::string_view str) noexcept {
    uint32_t hash = 2166136261U;
    for (unsigned char c : str) {
        hash ^= c;
        hash *= 16777619U;
    }
    return hash;
}

/// IEEE 802.3 CRC32 calculation.
uint32_t Crc32(std::span<const std::byte> data) noexcept;

/// Little-endian binary writer.
class BinaryWriter {
public:
    void WriteU8(uint8_t v) { buffer_.push_back(static_cast<std::byte>(v)); }

    void WriteU16(uint16_t v) {
        WriteU8(static_cast<uint8_t>(v & 0xFF));
        WriteU8(static_cast<uint8_t>((v >> 8) & 0xFF));
    }

    void WriteU32(uint32_t v) {
        WriteU8(static_cast<uint8_t>(v & 0xFF));
        WriteU8(static_cast<uint8_t>((v >> 8) & 0xFF));
        WriteU8(static_cast<uint8_t>((v >> 16) & 0xFF));
        WriteU8(static_cast<uint8_t>((v >> 24) & 0xFF));
    }

    void WriteU64(uint64_t v) {
        for (int i = 0; i < 8; ++i) {
            WriteU8(static_cast<uint8_t>((v >> (i * 8)) & 0xFF));
        }
    }

    void WriteI64(int64_t v) {
        uint64_t u = 0;
        std::memcpy(&u, &v, sizeof(u));
        WriteU64(u);
    }

    void WriteF32(float v) {
        uint32_t u = 0;
        std::memcpy(&u, &v, sizeof(u));
        WriteU32(u);
    }

    void WriteF64(double v) {
        uint64_t u = 0;
        std::memcpy(&u, &v, sizeof(u));
        WriteU64(u);
    }

    void WriteBytes(std::span<const std::byte> data) {
        buffer_.insert(buffer_.end(), data.begin(), data.end());
    }

    void WriteString(std::string_view str) {
        WriteU32(static_cast<uint32_t>(str.size()));
        const auto* ptr = reinterpret_cast<const std::byte*>(str.data());
        buffer_.insert(buffer_.end(), ptr, ptr + str.size());
    }

    void AlignTo(size_t alignment) {
        if (alignment <= 1) return;
        size_t rem = buffer_.size() % alignment;
        if (rem != 0) {
            size_t pad = alignment - rem;
            buffer_.insert(buffer_.end(), pad, std::byte{0});
        }
    }

    void PatchU32(size_t offset, uint32_t v) {
        buffer_[offset + 0] = static_cast<std::byte>(v & 0xFF);
        buffer_[offset + 1] = static_cast<std::byte>((v >> 8) & 0xFF);
        buffer_[offset + 2] = static_cast<std::byte>((v >> 16) & 0xFF);
        buffer_[offset + 3] = static_cast<std::byte>((v >> 24) & 0xFF);
    }

    size_t Size() const noexcept { return buffer_.size(); }
    const std::vector<std::byte>& Data() const noexcept { return buffer_; }
    std::vector<std::byte> Take() noexcept { return std::move(buffer_); }

private:
    std::vector<std::byte> buffer_;
};

/// Little-endian binary reader over a non-owning span.
class BinaryReader {
public:
    explicit BinaryReader(std::span<const std::byte> data) noexcept : data_(data) {}

    bool HasBytes(size_t count) const noexcept { return offset_ + count <= data_.size(); }
    size_t Offset() const noexcept { return offset_; }
    size_t Remaining() const noexcept { return data_.size() - offset_; }

    Result<void> Seek(size_t pos) {
        if (pos > data_.size()) {
            return std::unexpected(Error{"BinaryReader seek out of bounds"});
        }
        offset_ = pos;
        return {};
    }

    Result<uint8_t> ReadU8() {
        if (!HasBytes(1)) return std::unexpected(Error{"Unexpected EOF reading u8"});
        return static_cast<uint8_t>(data_[offset_++]);
    }

    Result<uint16_t> ReadU16() {
        if (!HasBytes(2)) return std::unexpected(Error{"Unexpected EOF reading u16"});
        uint16_t v = static_cast<uint16_t>(data_[offset_]) |
                     (static_cast<uint16_t>(data_[offset_ + 1]) << 8);
        offset_ += 2;
        return v;
    }

    Result<uint32_t> ReadU32() {
        if (!HasBytes(4)) return std::unexpected(Error{"Unexpected EOF reading u32"});
        uint32_t v = static_cast<uint32_t>(data_[offset_]) |
                     (static_cast<uint32_t>(data_[offset_ + 1]) << 8) |
                     (static_cast<uint32_t>(data_[offset_ + 2]) << 16) |
                     (static_cast<uint32_t>(data_[offset_ + 3]) << 24);
        offset_ += 4;
        return v;
    }

    Result<uint64_t> ReadU64() {
        if (!HasBytes(8)) return std::unexpected(Error{"Unexpected EOF reading u64"});
        uint64_t v = 0;
        for (int i = 0; i < 8; ++i) {
            v |= (static_cast<uint64_t>(data_[offset_ + i]) << (i * 8));
        }
        offset_ += 8;
        return v;
    }

    Result<int64_t> ReadI64() {
        auto u = ReadU64();
        if (!u) return std::unexpected(u.error());
        int64_t v = 0;
        std::memcpy(&v, &(*u), sizeof(v));
        return v;
    }

    Result<float> ReadF32() {
        auto u = ReadU32();
        if (!u) return std::unexpected(u.error());
        float v = 0;
        std::memcpy(&v, &(*u), sizeof(v));
        return v;
    }

    Result<double> ReadF64() {
        auto u = ReadU64();
        if (!u) return std::unexpected(u.error());
        double v = 0;
        std::memcpy(&v, &(*u), sizeof(v));
        return v;
    }

    Result<std::span<const std::byte>> ReadBytes(size_t count) {
        if (!HasBytes(count)) return std::unexpected(Error{"Unexpected EOF reading bytes"});
        auto span = data_.subspan(offset_, count);
        offset_ += count;
        return span;
    }

    Result<std::string_view> ReadString() {
        auto len = ReadU32();
        if (!len) return std::unexpected(len.error());
        auto bytes = ReadBytes(*len);
        if (!bytes) return std::unexpected(bytes.error());
        return std::string_view(reinterpret_cast<const char*>(bytes->data()), bytes->size());
    }

private:
    std::span<const std::byte> data_;
    size_t offset_ = 0;
};

} // namespace core
} // namespace prism

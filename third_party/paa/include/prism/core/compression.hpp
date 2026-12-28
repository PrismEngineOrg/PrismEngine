#pragma once

#include "prism/core/binary.hpp"
#include <cstdint>
#include <span>
#include <vector>

namespace prism::core {

enum class CompressionCodec : uint8_t {
    Raw = 0,
    Lz = 1, // Built-in deterministic LZSS/RLE codec
};

/// Compresses input bytes using the specified codec.
Result<std::vector<std::byte>> Compress(std::span<const std::byte> input, CompressionCodec codec);

/// Decompresses input bytes using the specified codec, expecting `uncompressedSize` bytes.
Result<std::vector<std::byte>> Decompress(std::span<const std::byte> input,
                                          size_t uncompressedSize,
                                          CompressionCodec codec);

} // namespace prism::core

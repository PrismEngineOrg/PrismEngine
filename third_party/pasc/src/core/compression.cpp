#include "prism/core/compression.hpp"
#include <algorithm>

namespace prism::core {

Result<std::vector<std::byte>> Compress(std::span<const std::byte> input, CompressionCodec codec) {
    if (codec == CompressionCodec::Raw) {
        return std::vector<std::byte>(input.begin(), input.end());
    }
    if (codec == CompressionCodec::Lz) {
        // Simple deterministic PackBits-style RLE + literal run codec
        std::vector<std::byte> out;
        out.reserve(input.size());
        size_t i = 0;
        while (i < input.size()) {
            // Check for run of identical bytes (min 3)
            size_t run = 1;
            while (i + run < input.size() && run < 128 && input[i + run] == input[i]) {
                ++run;
            }
            if (run >= 3) {
                out.push_back(static_cast<std::byte>(0x80 | (run - 1)));
                out.push_back(input[i]);
                i += run;
            } else {
                // Literal run
                size_t litStart = i;
                size_t litLen = 0;
                while (i < input.size() && litLen < 128) {
                    size_t nextRun = 1;
                    while (i + nextRun < input.size() && nextRun < 3 && input[i + nextRun] == input[i]) {
                        ++nextRun;
                    }
                    if (nextRun >= 3 && litLen > 0) break;
                    ++i;
                    ++litLen;
                }
                out.push_back(static_cast<std::byte>(litLen - 1));
                out.insert(out.end(), input.begin() + litStart, input.begin() + litStart + litLen);
            }
        }
        return out;
    }
    return std::unexpected(Error{"Unsupported compression codec"});
}

Result<std::vector<std::byte>> Decompress(std::span<const std::byte> input,
                                          size_t uncompressedSize,
                                          CompressionCodec codec) {
    if (codec == CompressionCodec::Raw) {
        if (input.size() != uncompressedSize) {
            return std::unexpected(Error{"Raw payload size mismatch"});
        }
        return std::vector<std::byte>(input.begin(), input.end());
    }
    if (codec == CompressionCodec::Lz) {
        std::vector<std::byte> out;
        out.reserve(uncompressedSize);
        size_t i = 0;
        while (i < input.size()) {
            uint8_t ctrl = static_cast<uint8_t>(input[i++]);
            if (ctrl & 0x80) {
                size_t count = (ctrl & 0x7F) + 1;
                if (i >= input.size()) return std::unexpected(Error{"Truncated LZ stream"});
                std::byte val = input[i++];
                out.insert(out.end(), count, val);
            } else {
                size_t count = (ctrl & 0x7F) + 1;
                if (i + count > input.size()) return std::unexpected(Error{"Truncated LZ literal run"});
                out.insert(out.end(), input.begin() + i, input.begin() + i + count);
                i += count;
            }
        }
        if (out.size() != uncompressedSize) {
            return std::unexpected(Error{"Decompressed size mismatch"});
        }
        return out;
    }
    return std::unexpected(Error{"Unsupported decompression codec"});
}

} // namespace prism::core

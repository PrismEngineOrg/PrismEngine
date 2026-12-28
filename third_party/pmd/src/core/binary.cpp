#include "prism/core/binary.hpp"

namespace prism::core {

uint32_t Crc32(std::span<const std::byte> data) noexcept {
    uint32_t crc = 0xFFFFFFFFU;
    for (std::byte b : data) {
        crc ^= static_cast<uint8_t>(b);
        for (int i = 0; i < 8; ++i) {
            uint32_t mask = -(crc & 1U);
            crc = (crc >> 1) ^ (0xEDB88320U & mask);
        }
    }
    return ~crc;
}

} // namespace prism::core

#include "prism/archive/paa.hpp"
#include <cassert>
#include <iostream>
#include <memory>

using namespace prism::archive;

namespace {

std::vector<std::byte> MakeBytes(std::string_view s) {
    std::vector<std::byte> v(s.size());
    for (size_t i = 0; i < s.size(); ++i) v[i] = static_cast<std::byte>(s[i]);
    return v;
}

} // namespace

void RunPaaTests() {
    // 1. Packing, 64-byte alignment, and already-compressed media skipping
    std::vector<PaaEntryInput> baseEntries = {
        {"shaders/basic.spv", MakeBytes("SHADER_DATA_AAAAAA_BBBBBB_CCCCCC"), prism::core::CompressionCodec::Lz},
        {"audio/theme.ogg", MakeBytes("OGG_COMPRESSED_STREAM"), prism::core::CompressionCodec::Lz},
    };
    auto baseBytes = WritePaaArchive(baseEntries, 64);
    assert(baseBytes.has_value());

    auto baseArchive = std::make_shared<PaaArchive>(*PaaArchive::OpenMemory(*baseBytes));
    assert(baseArchive->Alignment() == 64);
    auto off1 = baseArchive->GetEntryOffset("shaders/basic.spv");
    auto off2 = baseArchive->GetEntryOffset("audio/theme.ogg");
    assert(off1.has_value() && (*off1 % 64 == 0));
    assert(off2.has_value() && (*off2 % 64 == 0));

    // 2. CRC mismatch rejection
    auto corrupted = *baseBytes;
    corrupted.back() ^= std::byte{0xFF};
    auto badArchive = PaaArchive::OpenMemory(corrupted);
    assert(!badArchive.has_value());

    // 3. Mount override priority (base.paa < patch.paa)
    std::vector<PaaEntryInput> patchEntries = {
        {"shaders/basic.spv", MakeBytes("PATCHED_SHADER_V2"), prism::core::CompressionCodec::Raw},
    };
    auto patchBytes = WritePaaArchive(patchEntries, 64);
    assert(patchBytes.has_value());
    auto patchArchive = std::make_shared<PaaArchive>(*PaaArchive::OpenMemory(*patchBytes));

    PaaVfs vfs;
    vfs.Mount(baseArchive, 0);
    vfs.Mount(patchArchive, 10);

    auto shaderData = vfs.ReadAsset("shaders/basic.spv");
    assert(shaderData.has_value());
    assert(*shaderData == MakeBytes("PATCHED_SHADER_V2"));

    auto audioData = vfs.ReadAsset("audio/theme.ogg");
    assert(audioData.has_value());
    assert(*audioData == MakeBytes("OGG_COMPRESSED_STREAM"));

    std::cout << "[PASS] PAA Archive & VFS tests\n";
}

#include "FileSystem.h"
#include <cstdint>
#include <fstream>

bool FindEmbeddedAsset(const std::string& relPath, const uint8_t*& outData, size_t& outSize);

namespace {
bool TryReadDirect(const std::string& p, std::vector<char>& outData) {
    std::ifstream file(p, std::ios::binary | std::ios::ate);
    if (!file.is_open()) return false;
    std::streamsize size = file.tellg();
    if (size < 0) return false;
    file.seekg(0, std::ios::beg);
    outData.resize(static_cast<size_t>(size));
    return static_cast<bool>(file.read(outData.data(), size));
}

std::string StripAssetsPrefix(const std::string& path) {
    const std::string prefix = "assets/";
    if (path.rfind(prefix, 0) == 0) {
        return path.substr(prefix.size());
    }
    return path;
}
} // namespace

bool FileSystem::ReadFile(const std::string& path, std::vector<char>& outData) {
    if (TryReadDirect(path, outData)) return true;

    std::string rel = StripAssetsPrefix(path);

#if defined(__SWITCH__) || defined(__3DS__)
    if (TryReadDirect("romfs:/" + rel, outData)) return true;
    if (TryReadDirect("romfs:/" + path, outData)) return true;
#endif

#if defined(__NDS__)
    if (TryReadDirect("nitro:/" + rel, outData)) return true;
    if (TryReadDirect("nitro:/" + path, outData)) return true;
#endif

#if defined(__WII__) || defined(__GAMECUBE__) || defined(__WIIU__)
    if (TryReadDirect("sd:/" + path, outData)) return true;
#endif

    const uint8_t* embData = nullptr;
    size_t embSize = 0;
    if (FindEmbeddedAsset(rel, embData, embSize) || FindEmbeddedAsset(path, embData, embSize)) {
        outData.assign(reinterpret_cast<const char*>(embData),
                       reinterpret_cast<const char*>(embData) + embSize);
        return true;
    }

    return false;
}

bool FileSystem::Exists(const std::string& path) {
    std::vector<char> dummy;
    return ReadFile(path, dummy);
}

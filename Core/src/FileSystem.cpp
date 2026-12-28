#include "FileSystem.h"
#include <fstream>

namespace prism::fs {

namespace {
prism::archive::PaaVfs& GetVfs() {
    static prism::archive::PaaVfs vfs;
    return vfs;
}
} // namespace

void FileSystem::MountArchive(std::shared_ptr<const prism::archive::PaaArchive> archive, int32_t priority) {
    GetVfs().Mount(std::move(archive), priority);
}

bool FileSystem::ReadFile(const std::string& path, std::vector<char>& outData) {
    if (auto res = GetVfs().ReadAsset(path); res.has_value()) {
        outData.resize(res->size());
        for (size_t i = 0; i < res->size(); ++i) {
            outData[i] = static_cast<char>((*res)[i]);
        }
        return true;
    }
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file) return false;
    auto size = file.tellg();
    file.seekg(0, std::ios::beg);
    outData.resize(static_cast<size_t>(size));
    return static_cast<bool>(file.read(outData.data(), size));
}

bool FileSystem::Exists(const std::string& path) {
    if (GetVfs().ReadAsset(path).has_value()) return true;
    std::ifstream file(path);
    return file.good();
}

} // namespace prism::fs

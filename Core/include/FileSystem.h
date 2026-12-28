#pragma once
#include "prism/archive/paa.hpp"
#include <memory>
#include <string>
#include <vector>

namespace prism::fs {

class FileSystem {
public:
    static bool ReadFile(const std::string& path, std::vector<char>& outData);
    static bool Exists(const std::string& path);
    static void MountArchive(std::shared_ptr<const prism::archive::PaaArchive> archive, int32_t priority = 0);
};

} // namespace prism::fs

using FileSystem = prism::fs::FileSystem;

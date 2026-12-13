#pragma once
#include <string>
#include <vector>

class FileSystem {
public:
    static bool ReadFile(const std::string& path, std::vector<char>& outData);
    static bool Exists(const std::string& path);
};

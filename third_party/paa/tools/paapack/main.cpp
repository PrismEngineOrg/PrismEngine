#include "prism/archive/paa.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace {

void PrintUsage() {
    std::cerr << "Usage: paapack <input_dir> -o <output.paa> [--align 16|64] [--compress raw|lz]\n";
}

} // namespace

int main(int argc, char** argv) {
    std::string inputDir;
    std::string outputPath;
    uint32_t alignment = 16;
    prism::core::CompressionCodec codec = prism::core::CompressionCodec::Lz;

    for (int i = 1; i < argc; ++i) {
        std::string_view arg(argv[i]);
        if (arg == "-o" && i + 1 < argc) {
            outputPath = argv[++i];
        } else if (arg == "--align" && i + 1 < argc) {
            alignment = static_cast<uint32_t>(std::stoul(argv[++i]));
        } else if (arg == "--compress" && i + 1 < argc) {
            std::string_view c(argv[++i]);
            if (c == "raw") codec = prism::core::CompressionCodec::Raw;
            else if (c == "lz") codec = prism::core::CompressionCodec::Lz;
            else {
                std::cerr << "Unknown compression codec: " << c << "\n";
                return 1;
            }
        } else if (inputDir.empty()) {
            inputDir = std::string(arg);
        }
    }

    if (inputDir.empty() || outputPath.empty()) {
        PrintUsage();
        return 1;
    }

    std::vector<prism::archive::PaaEntryInput> entries;
    fs::path basePath(inputDir);
    for (const auto& entry : fs::recursive_directory_iterator(basePath)) {
        if (!entry.is_regular_file()) continue;
        fs::path rel = fs::relative(entry.path(), basePath);
        std::string vpath = rel.generic_string();

        std::ifstream ifs(entry.path(), std::ios::binary | std::ios::ate);
        if (!ifs) {
            std::cerr << "Failed to read file: " << entry.path() << "\n";
            return 1;
        }
        auto sz = ifs.tellg();
        ifs.seekg(0, std::ios::beg);
        std::vector<std::byte> data(static_cast<size_t>(sz));
        if (!ifs.read(reinterpret_cast<char*>(data.data()), sz)) {
            std::cerr << "Failed to read file bytes: " << entry.path() << "\n";
            return 1;
        }
        entries.push_back({std::move(vpath), std::move(data), codec});
    }

    auto res = prism::archive::WritePaaFile(outputPath, entries, alignment);
    if (!res) {
        std::cerr << "Error writing .paa: " << res.error().Format() << "\n";
        return 1;
    }
    return 0;
}

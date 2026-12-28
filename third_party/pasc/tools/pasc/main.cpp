#include "prism/anim/compiler.hpp"
#include "prism/anim/lexer.hpp"
#include "prism/anim/pac.hpp"
#include "prism/anim/parser.hpp"
#include "prism/anim/type_checker.hpp"
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace {

void PrintUsage() {
    std::cerr << "Usage: pasc compile <input.pas> -o <output.pac> [--prefix <dir>] [--compress raw|lz]\n";
}

} // namespace

int main(int argc, char** argv) {
    if (argc < 2 || std::string_view(argv[1]) != "compile") {
        PrintUsage();
        return 1;
    }

    std::string inputPath;
    std::string outputPath;
    std::string prefix;
    prism::core::CompressionCodec codec = prism::core::CompressionCodec::Raw;

    for (int i = 2; i < argc; ++i) {
        std::string_view arg(argv[i]);
        if (arg == "-o" && i + 1 < argc) {
            outputPath = argv[++i];
        } else if (arg == "--prefix" && i + 1 < argc) {
            prefix = argv[++i];
        } else if (arg == "--compress" && i + 1 < argc) {
            std::string_view c(argv[++i]);
            if (c == "raw") codec = prism::core::CompressionCodec::Raw;
            else if (c == "lz") codec = prism::core::CompressionCodec::Lz;
            else {
                std::cerr << "Unknown compression codec: " << c << "\n";
                return 1;
            }
        } else if (inputPath.empty()) {
            inputPath = std::string(arg);
        }
    }

    if (inputPath.empty() || outputPath.empty()) {
        PrintUsage();
        return 1;
    }

    std::ifstream ifs(inputPath);
    if (!ifs) {
        std::cerr << "Failed to open input file: " << inputPath << "\n";
        return 1;
    }
    std::ostringstream ss;
    ss << ifs.rdbuf();
    std::string source = ss.str();

    auto tokens = prism::anim::LexPas(source);
    if (!tokens) {
        std::cerr << "Lex error: " << tokens.error().Format() << "\n";
        return 1;
    }

    auto prog = prism::anim::ParsePas(*tokens);
    if (!prog) {
        std::cerr << "Parse error: " << prog.error().Format() << "\n";
        return 1;
    }

    auto tc = prism::anim::TypeCheckPas(*prog);
    if (!tc) {
        std::cerr << "Type error: " << tc.error().Format() << "\n";
        return 1;
    }

    auto compiled = prism::anim::CompilePas(*prog);
    if (!compiled) {
        std::cerr << "Compile error: " << compiled.error().Format() << "\n";
        return 1;
    }

    std::vector<prism::anim::PacEntryInput> entries;
    for (auto& anim : *compiled) {
        std::string path = prefix.empty() ? anim.name : (prefix + "/" + anim.name);
        entries.push_back({std::move(path), std::move(anim), codec});
    }

    auto res = prism::anim::WritePacFile(outputPath, entries);
    if (!res) {
        std::cerr << "Write error: " << res.error().Format() << "\n";
        return 1;
    }

    return 0;
}

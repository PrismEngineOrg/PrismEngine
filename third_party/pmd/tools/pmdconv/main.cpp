#include "prism/model/pmd.hpp"
#include <iostream>
#include <string>

int main(int argc, char** argv) {
    if (argc < 4 || std::string_view(argv[2]) != "-o") {
        std::cerr << "Usage: pmdconv <input.obj> -o <output.pmd>\n";
        return 1;
    }

    auto model = prism::model::ImportObjFile(argv[1]);
    if (!model) {
        std::cerr << "Import error: " << model.error().Format() << "\n";
        return 1;
    }

    auto res = prism::model::WritePmdFile(argv[3], *model);
    if (!res) {
        std::cerr << "Write error: " << res.error().Format() << "\n";
        return 1;
    }
    return 0;
}

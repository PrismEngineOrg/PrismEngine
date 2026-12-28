#include "prism/model/pmd.hpp"
#include <cassert>
#include <iostream>

int main() {
    // 1. Programmatic Model construction + .pmd round-trip
    prism::model::Model m;
    uint32_t matId = m.AddMaterial({"HeroMat", {0.8f, 0.2f, 0.1f}, 1.0f, 0.1f, 0.5f, "hero.png"});
    m.AddBone({"Root", -1, {0, 0, 0}, {0, 0, 0, 1}, {1, 1, 1}});
    m.AddMesh({"Cube", matId, {
        {{0, 0, 0}, {0, 0, 1}, {0, 0}},
        {{1, 0, 0}, {0, 0, 1}, {1, 0}},
        {{0, 1, 0}, {0, 0, 1}, {0, 1}},
    }, {0, 1, 2}});

    auto bytes = prism::model::WritePmd(m);
    assert(bytes.has_value());
    auto loaded = prism::model::ReadPmd(*bytes);
    assert(loaded.has_value());
    assert(loaded->materials.size() == 1 && loaded->materials[0].name == "HeroMat");
    assert(loaded->bones.size() == 1 && loaded->bones[0].name == "Root");
    assert(loaded->meshes.size() == 1 && loaded->meshes[0].indices.size() == 3);

    // 2. OBJ import -> .pmd round-trip
    const char* obj = "v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\n";
    auto objModel = prism::model::ImportObj(obj, "Tri");
    assert(objModel.has_value());
    assert(objModel->meshes[0].vertices.size() == 3);
    assert(objModel->meshes[0].indices.size() == 3);

    std::cout << "[PASS] PMD & OBJ converter tests\n";
    return 0;
}

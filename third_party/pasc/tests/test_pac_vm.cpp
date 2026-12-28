#include "prism/anim/compiler.hpp"
#include "prism/anim/lexer.hpp"
#include "prism/anim/pac.hpp"
#include "prism/anim/parser.hpp"
#include "prism/anim/type_checker.hpp"
#include "prism/anim/vm.hpp"
#include "embedded_sample_pac.hpp"
#include <cassert>
#include <cmath>
#include <iostream>
#include <unordered_map>

using namespace prism::anim;

namespace {

class MockWorldBridge : public IWorldBridge {
public:
    ObjectHandle GetObject(std::string_view name) override {
        for (const auto& [h, n] : names) {
            if (n == name) return h;
        }
        return kInvalidObject;
    }

    ObjectHandle CreateObject(TypeId type, std::string_view name) override {
        ObjectHandle h = nextHandle++;
        types[h] = type;
        names[h] = std::string(name);
        return h;
    }

    void DeleteObject(ObjectHandle handle) override {
        deleted.push_back(handle);
    }

    void SetProperty(ObjectHandle handle, PropId prop, const Value& value) override {
        props[handle][prop] = value;
    }

    void SetBoneTransform(ObjectHandle rigHandle,
                          std::string_view boneName,
                          PropId prop,
                          const Value& value) override {
        boneProps[rigHandle][std::string(boneName)][prop] = value;
    }

    ObjectHandle nextHandle = 1;
    std::unordered_map<ObjectHandle, TypeId> types;
    std::unordered_map<ObjectHandle, std::string> names;
    std::unordered_map<ObjectHandle, std::unordered_map<PropId, Value>> props;
    std::unordered_map<ObjectHandle, std::unordered_map<std::string, std::unordered_map<PropId, Value>>> boneProps;
    std::vector<ObjectHandle> deleted;
};

} // namespace

void RunPacVmTests() {
    // 1. Round-trip .pas -> .pac -> OpenMemory -> Resolve("Character1.Walking") & ("Character1/Walking")
    const char* src = R"(
        meta { space: "2D", fps: 60, version: 1 }
        anim Walking() {
            let s = create<Sprite>("Player")
            s.pos = vec2(0, 0)
            s.pos = lerp(vec2(0, 0), vec2(120, 0), 1s, linear)
            wait 1s
        }
    )";
    auto tokens = LexPas(src);
    assert(tokens.has_value());
    auto prog = ParsePas(*tokens);
    assert(prog.has_value());
    assert(TypeCheckPas(*prog).has_value());
    auto compiled = CompilePas(*prog);
    assert(compiled.has_value());

    PacEntryInput entry{"Character1.Walking", (*compiled)[0], prism::core::CompressionCodec::Lz};
    auto pacBytes = WritePacBundle(std::span{&entry, 1});
    assert(pacBytes.has_value());

    auto bundle = PacBundle::OpenMemory(*pacBytes);
    assert(bundle.has_value());

    auto animDot = bundle->Resolve("Character1.Walking");
    auto animSlash = bundle->Resolve("Character1/Walking");
    assert(animDot.has_value());
    assert(animSlash.has_value());

    // 2. Deterministic fiber execution across 60 Hz and 144 Hz
    MockWorldBridge bridge60;
    AnimVm vm60(*animDot, bridge60);
    for (int i = 0; i < 60; ++i) vm60.Update(1.0 / 60.0);

    MockWorldBridge bridge144;
    AnimVm vm144(*animSlash, bridge144);
    for (int i = 0; i < 144; ++i) vm144.Update(1.0 / 144.0);

    auto pos60 = std::get<Vec2>(bridge60.props[1][PropId::Position]);
    auto pos144 = std::get<Vec2>(bridge144.props[1][PropId::Position]);
    assert(std::abs(pos60.x - 120.0f) < 0.01f);
    assert(std::abs(pos144.x - 120.0f) < 0.01f);

    // 3. Embedded .pac verification (zero disk I/O)
    auto embeddedBundle = PacBundle::OpenMemory(kEmbeddedSamplePac);
    assert(embeddedBundle.has_value());
    auto embeddedAnim = embeddedBundle->Resolve("EmbeddedWalk");
    assert(embeddedAnim.has_value());

    std::cout << "[PASS] PAC & Fiber VM tests\n";
}

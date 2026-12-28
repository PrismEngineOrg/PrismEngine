#include "prism/anim/lexer.hpp"
#include "prism/anim/parser.hpp"
#include "prism/anim/type_checker.hpp"
#include <cassert>
#include <iostream>

using namespace prism::anim;

void RunLexerParserTests() {
    // Valid .pas source
    {
        const char* src = R"(
            // Comment
            meta { space: "2D", fps: 60, version: 1 }
            anim Intro(cam: Camera) {
                let hero = create<Sprite>("Hero")
                hero.texture = "hero.png"
                hero.pos = lerp(vec2(0, 0), vec2(100, 50), 500ms, easeOutCubic)
                spawn {
                    let rig = get<Rig>("HeroRig")
                    rig.bone("Head").rot = quat(0, 0, 0, 1)
                }
                wait 30f
                delete hero
            }
        )";
        auto tokens = LexPas(src);
        assert(tokens.has_value());
        auto prog = ParsePas(*tokens);
        assert(prog.has_value());
        auto tc = TypeCheckPas(*prog);
        assert(tc.has_value());
    }

    // Invalid property compile error: Camera.texture
    {
        const char* badSrc = R"(
            anim Bad(cam: Camera) {
                cam.texture = "nope.png"
            }
        )";
        auto tokens = LexPas(badSrc);
        assert(tokens.has_value());
        auto prog = ParsePas(*tokens);
        assert(prog.has_value());
        auto tc = TypeCheckPas(*prog);
        assert(!tc.has_value());
        assert(tc.error().line == 3);
    }

    std::cout << "[PASS] Lexer, Parser & TypeChecker tests\n";
}

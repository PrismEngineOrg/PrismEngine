#include "prism/anim/compiler.hpp"
#include "prism/anim/lexer.hpp"
#include "prism/anim/pac.hpp"
#include "prism/anim/parser.hpp"
#include "prism/anim/type_checker.hpp"
#include "prism/archive/paa.hpp"
#include "prism/model/pmd.hpp"
#include "AnimBridge.h"
#include "Engine.h"
#include "FileSystem.h"
#include "Graphics/Renderer3D.h"
#include "Scene.h"
#include "Scene3D.h"
#include <SDL3/SDL.h>
#include <btBulletDynamicsCommon.h>

#include <algorithm>
#include <cmath>
#include <memory>
#include <string>
#include <vector>

namespace {

prism::model::Model MakeBoxModel(const std::string& name, prism::model::Vec3 color) {
    prism::model::Model m;
    uint32_t mat = m.AddMaterial({name + "Mat", color, 1.0f, 0.2f, 0.5f, ""});
    const float h = 0.5f;
    m.AddMesh({name, mat, {
        {{-h, -h,  h}}, {{ h, -h,  h}}, {{ h,  h,  h}}, {{-h,  h,  h}},
        {{-h, -h, -h}}, {{ h, -h, -h}}, {{ h,  h, -h}}, {{-h,  h, -h}},
    }, {
        0, 1, 2,  0, 2, 3,
        5, 4, 7,  5, 7, 6,
        4, 0, 3,  4, 3, 7,
        1, 5, 6,  1, 6, 2,
        3, 2, 6,  3, 6, 7,
        4, 5, 1,  4, 1, 0,
    }});
    return m;
}

struct Portal {
    bool active = false;
    prism::gfx::Vec3 pos{0.0f, 1.2f, 0.0f};
};

} // namespace

int main() {
    Engine engine;
    EngineConfig cfg;
    cfg.title = "PrismPortal (3D+2D Z-Layers | WASD=Move, Arrows=Look, 1/2=Portals, F=Grab Cube)";
    cfg.width = 1280;
    cfg.height = 720;
    cfg.targetFPS = 60;
    cfg.clearColor = {20, 24, 32, 255};
    if (!engine.Init(cfg)) return 1;

    const std::string pasSource = R"(
        meta { space: "2D", fps: 60, version: 1 }
        anim DoorSlide() {
            let door = get<Node2D>("Root2D")
            door.pos = vec2(0, 0)
            door.pos = lerp(vec2(0, 0), vec2(2.6, 0), 0.6s, easeOutCubic)
            wait 0.6s
        }
    )";
    std::vector<std::byte> pasBytes(pasSource.size());
    for (size_t i = 0; i < pasSource.size(); ++i) pasBytes[i] = static_cast<std::byte>(pasSource[i]);
    prism::archive::PaaEntryInput pasEntry{"anims/door.pas", pasBytes, prism::core::CompressionCodec::Lz};
    if (auto paaBytes = prism::archive::WritePaaArchive(std::span{&pasEntry, 1}, 64)) {
        if (auto arch = prism::archive::PaaArchive::OpenMemory(*paaBytes)) {
            prism::fs::FileSystem::MountArchive(std::make_shared<prism::archive::PaaArchive>(std::move(*arch)), 10);
        }
    }

    auto root2D = std::make_shared<Node>("Root2D");
    auto exitDoorNode = root2D->AddChild<Node>("ExitDoor");
    prism::engine::AnimRunner animRunner(root2D);
    std::optional<prism::anim::CompiledAnim> doorSlideAnim;
    std::vector<char> loadedPas;
    if (prism::fs::FileSystem::ReadFile("anims/door.pas", loadedPas)) {
        std::string src(loadedPas.begin(), loadedPas.end());
        if (auto toks = prism::anim::LexPas(src)) {
            if (auto prog = prism::anim::ParsePas(*toks)) {
                if (prism::anim::TypeCheckPas(*prog)) {
                    if (auto comp = prism::anim::CompilePas(*prog)) {
                        prism::anim::PacEntryInput pe{"Chamber.DoorSlide", (*comp)[0], prism::core::CompressionCodec::Raw};
                        if (auto pac = prism::anim::WritePacBundle(std::span{&pe, 1})) {
                            if (auto bundle = prism::anim::PacBundle::OpenMemory(*pac)) {
                                if (auto anim = bundle->Resolve("Chamber.DoorSlide")) {
                                    doorSlideAnim = *anim;
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    // 2. .pmd 3D Models
    auto wallModel   = std::make_shared<prism::model::Model>(*prism::model::ReadPmd(*prism::model::WritePmd(MakeBoxModel("Wall",   {0.78f, 0.80f, 0.84f}))));
    auto cubeModel   = std::make_shared<prism::model::Model>(*prism::model::ReadPmd(*prism::model::WritePmd(MakeBoxModel("Cube",   {0.85f, 0.45f, 0.65f}))));
    auto buttonModel = std::make_shared<prism::model::Model>(*prism::model::ReadPmd(*prism::model::WritePmd(MakeBoxModel("Button", {0.90f, 0.20f, 0.20f}))));
    auto doorModel   = std::make_shared<prism::model::Model>(*prism::model::ReadPmd(*prism::model::WritePmd(MakeBoxModel("Door",   {0.25f, 0.30f, 0.38f}))));
    auto blueModel   = std::make_shared<prism::model::Model>(*prism::model::ReadPmd(*prism::model::WritePmd(MakeBoxModel("BlueP",  {0.15f, 0.60f, 1.00f}))));
    auto orangeModel = std::make_shared<prism::model::Model>(*prism::model::ReadPmd(*prism::model::WritePmd(MakeBoxModel("OrangeP",{1.00f, 0.50f, 0.10f}))));

    // 3. Chamber State
    prism::scene::Camera3D camera("PlayerCam");
    camera.position = {0.0f, 1.4f, 4.0f};
    camera.fovDegrees = 65.0f;

    float playerYaw = 0.0f;
    float playerPitch = 0.0f;
    float velY = 0.0f;
    bool grounded = true;
    bool paused = false;
    bool escWasDown = false;

    prism::gfx::Vec3 cubePos{-2.5f, 0.5f, -2.0f};
    bool holdingCube = false;

    const prism::gfx::Vec3 buttonPos{2.5f, 0.1f, -3.5f};
    bool doorOpen = false;
    bool chamberComplete = false;

    Portal bluePortal{true, {-4.5f, 1.2f, -2.0f}};
    Portal orangePortal{true, {4.5f, 1.2f, -2.0f}};
    float portalCooldown = 0.0f;

    prism::gfx::Renderer3D renderer3D;
    renderer3D.Resize(cfg.width, cfg.height);

    engine.SetOnRender([&](Renderer2D& r) {
        // --- Z-LAYER 0: 3D Test Chamber ---
        renderer3D.ClearDepth();

        // Chamber Pillars / Walls (enclosed 4 walls + floor + ceiling)
        renderer3D.DrawMesh(r, *wallModel, {-5.0f, 1.5f, -0.5f}, 0.0f, {0.5f, 3.0f, 13.0f}, camera, playerYaw, playerPitch);
        renderer3D.DrawMesh(r, *wallModel, { 5.0f, 1.5f, -0.5f}, 0.0f, {0.5f, 3.0f, 13.0f}, camera, playerYaw, playerPitch);
        renderer3D.DrawMesh(r, *wallModel, { 0.0f, 1.5f, -7.0f}, 0.0f, {10.5f, 3.0f, 0.5f}, camera, playerYaw, playerPitch);
        renderer3D.DrawMesh(r, *wallModel, { 0.0f, 1.5f,  6.0f}, 0.0f, {10.5f, 3.0f, 0.5f}, camera, playerYaw, playerPitch);
        renderer3D.DrawMesh(r, *wallModel, { 0.0f, -0.25f, -0.5f}, 0.0f, {10.5f, 0.5f, 13.0f}, camera, playerYaw, playerPitch);
        renderer3D.DrawMesh(r, *wallModel, { 0.0f,  3.25f, -0.5f}, 0.0f, {10.5f, 0.5f, 13.0f}, camera, playerYaw, playerPitch);

        // Floor Button & Exit Door (animated by .pas/.pac DoorSlide)
        renderer3D.DrawMesh(r, *buttonModel, buttonPos, 0.0f, {1.2f, 0.2f, 1.2f}, camera, playerYaw, playerPitch);
        float doorX = root2D->position.x;
        if (doorX < 2.4f) {
            renderer3D.DrawMesh(r, *doorModel, {doorX, 1.2f, -6.5f}, 0.0f, {2.0f, 2.4f, 0.4f}, camera, playerYaw, playerPitch);
        }

        // Companion Cube
        renderer3D.DrawMesh(r, *cubeModel, cubePos, 0.0f, {0.8f, 0.8f, 0.8f}, camera, playerYaw, playerPitch);

        // Portals
        if (bluePortal.active) {
            renderer3D.DrawMesh(r, *blueModel, bluePortal.pos, 0.0f, {0.2f, 1.8f, 1.0f}, camera, playerYaw, playerPitch);
        }
        if (orangePortal.active) {
            renderer3D.DrawMesh(r, *orangeModel, orangePortal.pos, 0.0f, {0.2f, 1.8f, 1.0f}, camera, playerYaw, playerPitch);
        }

        // --- Z-LAYER 1: 2D HUD & Portal Crosshair ---
        const float cx = 640.0f;
        const float cy = 360.0f;
        r.DrawRect({cx - 10.0f, cy - 1.0f}, {20.0f, 2.0f}, {255, 255, 255, 220});
        r.DrawRect({cx - 1.0f, cy - 10.0f}, {2.0f, 20.0f}, {255, 255, 255, 220});

        // Portal Gun Indicators (Blue / Orange)
        r.DrawRect({cx - 26.0f, cy - 6.0f}, {8.0f, 12.0f},
                   bluePortal.active ? Color{40, 160, 255, 255} : Color{60, 60, 70, 200});
        r.DrawRect({cx + 18.0f, cy - 6.0f}, {8.0f, 12.0f},
                   orangePortal.active ? Color{255, 130, 30, 255} : Color{60, 60, 70, 200});

        // Top-left status bar (green when door open / chamber complete)
        r.DrawRect({20.0f, 20.0f}, {180.0f, 14.0f},
                   chamberComplete ? Color{60, 240, 120, 255}
                                   : (doorOpen ? Color{240, 220, 60, 255} : Color{200, 60, 60, 255}));

        // Pause Menu Overlay
        if (paused) {
            r.DrawRect({0.0f, 0.0f}, {1280.0f, 720.0f}, {10, 12, 18, 160});
            r.DrawRect({520.0f, 300.0f}, {240.0f, 120.0f}, {30, 36, 48, 240});
            r.DrawRect({540.0f, 320.0f}, {200.0f, 24.0f}, {80, 170, 255, 255});
            r.DrawRect({540.0f, 360.0f}, {200.0f, 16.0f}, {180, 190, 210, 255});
        }
    });

    bool fWasDown = false;
    engine.Run([&](Engine& e, float dt) {
        // Pause toggle (Esc)
        bool escDown = e.IsKeyDown(RawKey::Escape);
        if (escDown && !escWasDown) {
            paused = !paused;
            if (SDL_Window* win = SDL_GetKeyboardFocus()) {
                SDL_SetWindowRelativeMouseMode(win, !paused);
            }
        }
        escWasDown = escDown;
        if (paused) return;

        if (portalCooldown > 0.0f) portalCooldown -= dt;

        // Look (Mouse relative delta yaw + pitch, plus Left/Right arrows)
        float mdx = 0.0f, mdy = 0.0f;
        SDL_GetRelativeMouseState(&mdx, &mdy);
        playerYaw += mdx * 0.003f;
        playerPitch = std::clamp(playerPitch - mdy * 0.003f, -1.2f, 1.2f);
        if (e.IsKeyDown(RawKey::Left))  playerYaw -= 2.0f * dt;
        if (e.IsKeyDown(RawKey::Right)) playerYaw += 2.0f * dt;

        float fx = std::sin(playerYaw);
        float fz = -std::cos(playerYaw);
        float rx = std::cos(playerYaw);
        float rz = std::sin(playerYaw);

        float moveSpeed = 4.5f * dt;
        if (e.IsKeyDown(RawKey::W) || e.IsKeyDown(RawKey::Up)) {
            camera.position.x += fx * moveSpeed;
            camera.position.z += fz * moveSpeed;
        }
        if (e.IsKeyDown(RawKey::S) || e.IsKeyDown(RawKey::Down)) {
            camera.position.x -= fx * moveSpeed;
            camera.position.z -= fz * moveSpeed;
        }
        if (e.IsKeyDown(RawKey::A)) {
            camera.position.x -= rx * moveSpeed;
            camera.position.z -= rz * moveSpeed;
        }
        if (e.IsKeyDown(RawKey::D)) {
            camera.position.x += rx * moveSpeed;
            camera.position.z += rz * moveSpeed;
        }

        // Jump
        if (e.IsKeyDown(RawKey::Space) && grounded) {
            velY = 5.5f;
            grounded = false;
        }
        velY -= 14.0f * dt;
        camera.position.y += velY * dt;
        if (camera.position.y <= 1.4f) {
            camera.position.y = 1.4f;
            velY = 0.0f;
            grounded = true;
        }

        // Chamber bounds & Companion Cube collision
        camera.position.x = std::clamp(camera.position.x, -4.3f, 4.3f);
        camera.position.z = std::clamp(camera.position.z, -6.2f, 5.2f);
        if (!holdingCube) {
            float cdx = camera.position.x - cubePos.x;
            float cdz = camera.position.z - cubePos.z;
            float minDist = 0.9f;
            if (std::abs(cdx) < minDist && std::abs(cdz) < minDist) {
                if (std::abs(cdx) > std::abs(cdz)) {
                    camera.position.x = cubePos.x + (cdx >= 0.0f ? minDist : -minDist);
                } else {
                    camera.position.z = cubePos.z + (cdz >= 0.0f ? minDist : -minDist);
                }
            }
        }

        // Shoot Portals (1 = Blue, 2 = Orange)
        auto shootPortal = [&](Portal& p) {
            p.active = true;
            p.pos = {
                std::clamp(camera.position.x + fx * 3.5f, -4.6f, 4.6f),
                1.2f,
                std::clamp(camera.position.z + fz * 3.5f, -6.2f, 4.0f)
            };
        };
        if (e.IsKeyDown(RawKey::Num1)) shootPortal(bluePortal);
        if (e.IsKeyDown(RawKey::Num2)) shootPortal(orangePortal);

        // Grab / Drop Companion Cube (F)
        bool fDown = e.IsKeyDown(RawKey::F);
        if (fDown && !fWasDown) {
            if (holdingCube) {
                holdingCube = false;
                cubePos.y = 0.5f;
            } else {
                float dx = camera.position.x - cubePos.x;
                float dz = camera.position.z - cubePos.z;
                if (dx * dx + dz * dz < 9.0f) holdingCube = true;
            }
        }
        fWasDown = fDown;

        if (holdingCube) {
            cubePos = {camera.position.x + fx * 1.8f, 0.9f, camera.position.z + fz * 1.8f};
        }

        // Button & Door logic (cube OR player on button triggers .pas DoorSlide)
        float bdx = cubePos.x - buttonPos.x;
        float bdz = cubePos.z - buttonPos.z;
        float pdx = camera.position.x - buttonPos.x;
        float pdz = camera.position.z - buttonPos.z;
        bool wasOpen = doorOpen;
        doorOpen = (bdx * bdx + bdz * bdz < 1.8f) || (pdx * pdx + pdz * pdz < 1.8f);
        if (doorOpen && !wasOpen && doorSlideAnim.has_value()) {
            animRunner.Play(*doorSlideAnim);
        }
        if (doorOpen && camera.position.z < -5.8f) {
            chamberComplete = true;
        }

        // Portal Teleportation
        if (portalCooldown <= 0.0f && bluePortal.active && orangePortal.active) {
            auto distSq = [](const prism::gfx::Vec3& a, const prism::gfx::Vec3& b) {
                float dx = a.x - b.x;
                float dz = a.z - b.z;
                return dx * dx + dz * dz;
            };
            if (distSq(camera.position, bluePortal.pos) < 0.9f) {
                camera.position.x = orangePortal.pos.x;
                camera.position.z = orangePortal.pos.z;
                portalCooldown = 1.0f;
            } else if (distSq(camera.position, orangePortal.pos) < 0.9f) {
                camera.position.x = bluePortal.pos.x;
                camera.position.z = bluePortal.pos.z;
                portalCooldown = 1.0f;
            }
        }

        animRunner.Update(dt);
    });

    engine.Shutdown();
    return 0;
}

#pragma once
#include "Graphics.h"
#include <string>
#include <vector>
#include <memory>
#include <algorithm>
#include <cstdlib>
#include <cmath>

class Engine;

struct AABB {
    Vec2 min;
    Vec2 max;

    static AABB FromCenterSize(Vec2 center, Vec2 size) {
        Vec2 half = size * 0.5f;
        return { center - half, center + half };
    }

    bool Overlaps(const AABB& other) const {
        return (min.x <= other.max.x && max.x >= other.min.x) &&
               (min.y <= other.max.y && max.y >= other.min.y);
    }
};

namespace prism::scene {
using ::AABB;
}

class Node : public std::enable_shared_from_this<Node> {
public:
    std::string name = "Node";
    Vec2 position{ 0.0f, 0.0f };
    Vec2 scale{ 1.0f, 1.0f };
    bool visible = true;
    bool active = true;

    explicit Node(std::string nodeName = "Node") : name(std::move(nodeName)) {}
    virtual ~Node() = default;

    template <typename T, typename... Args>
    std::shared_ptr<T> AddChild(Args&&... args) {
        auto child = std::make_shared<T>(std::forward<Args>(args)...);
        child->m_Parent = this;
        m_Children.push_back(child);
        return child;
    }

    void RemoveChild(const std::shared_ptr<Node>& child) {
        auto it = std::find(m_Children.begin(), m_Children.end(), child);
        if (it != m_Children.end()) {
            if ((*it)->m_Parent == this) (*it)->m_Parent = nullptr;
            m_Children.erase(it);
        }
    }

    Vec2 GetGlobalPosition() const {
        if (!m_Parent) return position;
        return m_Parent->GetGlobalPosition() + (position * m_Parent->GetGlobalScale());
    }

    Vec2 GetGlobalScale() const {
        if (!m_Parent) return scale;
        return m_Parent->GetGlobalScale() * scale;
    }

    void UpdateTree(Engine& engine, float dt) {
        if (!active) return;
        OnUpdate(engine, dt);
        for (auto& child : m_Children) {
            child->UpdateTree(engine, dt);
        }
    }

    void RenderTree(Renderer2D& renderer) {
        if (!visible) return;
        OnRender(renderer);
        for (auto& child : m_Children) {
            child->RenderTree(renderer);
        }
    }

protected:
    virtual void OnUpdate(Engine& /*engine*/, float /*dt*/) {}
    virtual void OnRender(Renderer2D& /*renderer*/) {}

private:
    Node* m_Parent = nullptr;
    std::vector<std::shared_ptr<Node>> m_Children;
};

class RectNode : public Node {
public:
    Vec2 size{ 32.0f, 32.0f };
    Color color{ 255, 255, 255, 255 };

    RectNode(std::string name, Vec2 size, Color color)
        : Node(std::move(name)), size(size), color(color) {}

    AABB GetAABB() const {
        return AABB::FromCenterSize(GetGlobalPosition(), size * GetGlobalScale());
    }

protected:
    void OnRender(Renderer2D& renderer) override {
        Vec2 scaledSize = size * GetGlobalScale();
        Vec2 topLeft = GetGlobalPosition() - scaledSize * 0.5f;
        renderer.DrawRect(topLeft, scaledSize, color);
    }
};

class SpriteNode : public Node {
public:
    Sprite sprite;

    SpriteNode(std::string name, Sprite spr)
        : Node(std::move(name)), sprite(std::move(spr)) {}

    AABB GetAABB() const {
        Vec2 sz{ sprite.srcW, sprite.srcH };
        return AABB::FromCenterSize(GetGlobalPosition(), sz * GetGlobalScale());
    }

protected:
    void OnRender(Renderer2D& renderer) override {
        Vec2 sz{ sprite.srcW, sprite.srcH };
        Vec2 scaledSize = sz * GetGlobalScale();
        Vec2 topLeft = GetGlobalPosition() - scaledSize * 0.5f;
        renderer.DrawSprite(sprite, topLeft, GetGlobalScale());
    }
};

struct Particle {
    Vec2 pos;
    Vec2 velocity;
    Color color;
    float life = 1.0f;
    float maxLife = 1.0f;
    float size = 4.0f;
};

class ParticleEmitterNode : public Node {
public:
    int maxParticles = 150;
    float spawnRate = 30.0f;
    Vec2 emitterVelocity{ 0.0f, 0.0f };
    Color baseColor{ 255, 200, 100, 255 };
    float particleLifetime = 0.6f;
    float particleSize = 5.0f;
    bool emitting = true;

    ParticleEmitterNode(std::string name) : Node(std::move(name)) {}

    void EmitBurst(int count, Color color = { 255, 220, 120, 255 }) {
        for (int i = 0; i < count; ++i) {
            if (m_Particles.size() >= static_cast<size_t>(maxParticles)) break;
            float angle = static_cast<float>(rand()) / RAND_MAX * 6.2831853f;
            float speed = 40.0f + static_cast<float>(rand()) / RAND_MAX * 160.0f;
            Particle p;
            p.pos = GetGlobalPosition();
            p.velocity = { std::cos(angle) * speed, std::sin(angle) * speed };
            p.color = color;
            p.life = particleLifetime * (0.5f + 0.5f * (static_cast<float>(rand()) / RAND_MAX));
            p.maxLife = p.life;
            p.size = particleSize * (0.8f + 0.5f * (static_cast<float>(rand()) / RAND_MAX));
            m_Particles.push_back(p);
        }
    }

protected:
    void OnUpdate(Engine& /*engine*/, float dt) override {
        if (emitting && spawnRate > 0.0f) {
            m_SpawnTimer += dt;
            float interval = 1.0f / spawnRate;
            while (m_SpawnTimer >= interval) {
                m_SpawnTimer -= interval;
                if (m_Particles.size() < static_cast<size_t>(maxParticles)) {
                    float angle = static_cast<float>(rand()) / RAND_MAX * 6.2831853f;
                    float speed = 15.0f + static_cast<float>(rand()) / RAND_MAX * 50.0f;
                    Particle p;
                    p.pos = GetGlobalPosition();
                    p.velocity = { std::cos(angle) * speed + emitterVelocity.x, std::sin(angle) * speed + emitterVelocity.y };
                    p.color = baseColor;
                    p.life = particleLifetime;
                    p.maxLife = particleLifetime;
                    p.size = particleSize;
                    m_Particles.push_back(p);
                }
            }
        }

        for (auto it = m_Particles.begin(); it != m_Particles.end(); ) {
            it->pos = it->pos + it->velocity * dt;
            it->life -= dt;
            if (it->life <= 0.0f) {
                it = m_Particles.erase(it);
            } else {
                ++it;
            }
        }
    }

    void OnRender(Renderer2D& renderer) override {
        for (const auto& p : m_Particles) {
            float t = p.life / p.maxLife;
            Color c = p.color;
            c.a = static_cast<uint8_t>(c.a * std::clamp(t, 0.0f, 1.0f));
            Vec2 pSize{ p.size, p.size };
            renderer.DrawRect(p.pos - pSize * 0.5f, pSize, c);
        }
    }

private:
    std::vector<Particle> m_Particles;
    float m_SpawnTimer = 0.0f;
};

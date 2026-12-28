#pragma once
#include <algorithm>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <variant>
#include <vector>

namespace prism::dm {

struct ObjectHandle {
    uint32_t id = 0;
    uint32_t generation = 0;

    bool IsValid() const { return id != 0; }
    bool operator==(const ObjectHandle& o) const { return id == o.id && generation == o.generation; }
};

using AttributeValue = std::variant<int64_t, double, bool, std::string>;

template <typename... Args>
class Signal {
public:
    using Callback = std::function<void(Args...)>;

    uint64_t Connect(Callback cb) {
        uint64_t id = m_NextId++;
        m_Connections.push_back({id, std::move(cb), false});
        return id;
    }

    uint64_t Once(Callback cb) {
        uint64_t id = m_NextId++;
        m_Connections.push_back({id, std::move(cb), true});
        return id;
    }

    void Disconnect(uint64_t id) {
        m_Connections.erase(
            std::remove_if(m_Connections.begin(), m_Connections.end(),
                           [id](const Connection& c) { return c.id == id; }),
            m_Connections.end());
    }

    void Fire(Args... args) {
        auto snapshot = m_Connections;
        m_Connections.erase(
            std::remove_if(m_Connections.begin(), m_Connections.end(),
                           [](const Connection& c) { return c.once; }),
            m_Connections.end());
        for (auto& c : snapshot) {
            if (c.cb) c.cb(args...);
        }
    }

private:
    struct Connection {
        uint64_t id = 0;
        Callback cb;
        bool once = false;
    };
    std::vector<Connection> m_Connections;
    uint64_t m_NextId = 1;
};

class DataModel;

class Instance {
public:
    ObjectHandle Handle() const { return m_Handle; }
    const std::string& Name() const { return m_Name; }
    void SetName(std::string name) { m_Name = std::move(name); }
    const std::string& ClassName() const { return m_ClassName; }

    ObjectHandle Parent() const { return m_Parent; }
    const std::vector<ObjectHandle>& Children() const { return m_Children; }

    bool IsA(const std::string& className) const;

    void SetAttribute(const std::string& key, AttributeValue val);
    const AttributeValue* GetAttribute(const std::string& key) const;
    const std::unordered_map<std::string, AttributeValue>& GetAttributes() const { return m_Attributes; }

    void AddTag(const std::string& tag);
    void RemoveTag(const std::string& tag);
    bool HasTag(const std::string& tag) const;
    const std::unordered_set<std::string>& GetTags() const { return m_Tags; }

    Signal<std::string> AttributeChanged;

private:
    friend class DataModel;
    ObjectHandle m_Handle;
    std::string m_Name;
    std::string m_ClassName;
    ObjectHandle m_Parent;
    std::vector<ObjectHandle> m_Children;
    std::unordered_map<std::string, AttributeValue> m_Attributes;
    std::unordered_set<std::string> m_Tags;
};

class RunService {
public:
    Signal<double> Stepped;
    Signal<double> Heartbeat;
    Signal<double> RenderStepped;

    double timeScale = 1.0;
    double maxDt = 0.1;

    void Step(double rawDt) {
        double dt = std::clamp(rawDt, 0.0, maxDt) * timeScale;
        Stepped.Fire(dt);
        Heartbeat.Fire(dt);
        RenderStepped.Fire(dt);
    }
};

class DataModel {
public:
    DataModel();

    ObjectHandle Root() const { return m_Root; }
    ObjectHandle Workspace() const { return m_Workspace; }
    RunService& GetRunService() { return m_RunService; }

    ObjectHandle CreateInstance(const std::string& className, const std::string& name, ObjectHandle parent);
    void Destroy(ObjectHandle handle);
    ObjectHandle Clone(ObjectHandle handle, ObjectHandle newParent);

    Instance* Get(ObjectHandle handle);
    const Instance* Get(ObjectHandle handle) const;

    ObjectHandle FindFirstChild(ObjectHandle parent, const std::string& name) const;
    ObjectHandle FindFirstChildOfClass(ObjectHandle parent, const std::string& className) const;
    std::vector<ObjectHandle> GetDescendants(ObjectHandle root) const;
    std::vector<ObjectHandle> GetTagged(const std::string& tag) const;

    bool SaveSceneAtomic(const std::string& path) const;
    bool LoadScene(const std::string& path);

private:
    struct Slot {
        Instance inst;
        uint32_t generation = 1;
        bool alive = false;
    };

    std::vector<Slot> m_Slots;
    ObjectHandle m_Root;
    ObjectHandle m_Workspace;
    RunService m_RunService;
};

} // namespace prism::dm

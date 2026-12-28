#include "DataModel.h"
#include <filesystem>
#include <fstream>
#include <sstream>

namespace prism::dm {

bool Instance::IsA(const std::string& className) const {
    if (m_ClassName == className || className == "Instance") return true;
    if (className == "Node2D" && (m_ClassName == "Sprite2D" || m_ClassName == "Camera2D")) return true;
    if (className == "BasePart" && (m_ClassName == "Part" || m_ClassName == "MeshPart")) return true;
    return false;
}

void Instance::SetAttribute(const std::string& key, AttributeValue val) {
    m_Attributes[key] = std::move(val);
    AttributeChanged.Fire(key);
}

const AttributeValue* Instance::GetAttribute(const std::string& key) const {
    auto it = m_Attributes.find(key);
    return it != m_Attributes.end() ? &it->second : nullptr;
}

void Instance::AddTag(const std::string& tag) { m_Tags.insert(tag); }
void Instance::RemoveTag(const std::string& tag) { m_Tags.erase(tag); }
bool Instance::HasTag(const std::string& tag) const { return m_Tags.count(tag) > 0; }

DataModel::DataModel() {
    m_Slots.resize(1);
    m_Root = CreateInstance("DataModel", "Game", ObjectHandle{});
    m_Workspace = CreateInstance("Workspace", "Workspace", m_Root);
    CreateInstance("Lighting", "Lighting", m_Root);
    CreateInstance("SoundService", "SoundService", m_Root);
    CreateInstance("RunService", "RunService", m_Root);
}

ObjectHandle DataModel::CreateInstance(const std::string& className, const std::string& name, ObjectHandle parent) {
    uint32_t id = static_cast<uint32_t>(m_Slots.size());
    m_Slots.push_back({});
    Slot& s = m_Slots[id];
    s.alive = true;
    s.generation = 1;
    s.inst.m_Handle = {id, s.generation};
    s.inst.m_ClassName = className;
    s.inst.m_Name = name;
    s.inst.m_Parent = parent;

    if (Instance* p = Get(parent)) {
        p->m_Children.push_back(s.inst.m_Handle);
    }
    return s.inst.m_Handle;
}

void DataModel::Destroy(ObjectHandle handle) {
    Instance* inst = Get(handle);
    if (!inst) return;
    auto childrenCopy = inst->m_Children;
    for (ObjectHandle c : childrenCopy) {
        Destroy(c);
    }
    if (Instance* p = Get(inst->m_Parent)) {
        auto& ch = p->m_Children;
        ch.erase(std::remove(ch.begin(), ch.end(), handle), ch.end());
    }
    Slot& s = m_Slots[handle.id];
    s.alive = false;
    ++s.generation;
    s.inst.m_Children.clear();
}

ObjectHandle DataModel::Clone(ObjectHandle handle, ObjectHandle newParent) {
    const Instance* src = Get(handle);
    if (!src) return {};
    ObjectHandle copy = CreateInstance(src->m_ClassName, src->m_Name, newParent);
    if (Instance* dst = Get(copy)) {
        dst->m_Attributes = src->m_Attributes;
        dst->m_Tags = src->m_Tags;
    }
    auto childrenCopy = src->m_Children;
    for (ObjectHandle c : childrenCopy) {
        Clone(c, copy);
    }
    return copy;
}

Instance* DataModel::Get(ObjectHandle handle) {
    if (handle.id == 0 || handle.id >= m_Slots.size()) return nullptr;
    Slot& s = m_Slots[handle.id];
    if (!s.alive || s.generation != handle.generation) return nullptr;
    return &s.inst;
}

const Instance* DataModel::Get(ObjectHandle handle) const {
    if (handle.id == 0 || handle.id >= m_Slots.size()) return nullptr;
    const Slot& s = m_Slots[handle.id];
    if (!s.alive || s.generation != handle.generation) return nullptr;
    return &s.inst;
}

ObjectHandle DataModel::FindFirstChild(ObjectHandle parent, const std::string& name) const {
    const Instance* p = Get(parent);
    if (!p) return {};
    for (ObjectHandle c : p->m_Children) {
        if (const Instance* ci = Get(c); ci && ci->m_Name == name) return c;
    }
    return {};
}

ObjectHandle DataModel::FindFirstChildOfClass(ObjectHandle parent, const std::string& className) const {
    const Instance* p = Get(parent);
    if (!p) return {};
    for (ObjectHandle c : p->m_Children) {
        if (const Instance* ci = Get(c); ci && ci->IsA(className)) return c;
    }
    return {};
}

std::vector<ObjectHandle> DataModel::GetDescendants(ObjectHandle root) const {
    std::vector<ObjectHandle> out;
    const Instance* r = Get(root);
    if (!r) return out;
    for (ObjectHandle c : r->m_Children) {
        out.push_back(c);
        auto sub = GetDescendants(c);
        out.insert(out.end(), sub.begin(), sub.end());
    }
    return out;
}

std::vector<ObjectHandle> DataModel::GetTagged(const std::string& tag) const {
    std::vector<ObjectHandle> out;
    for (size_t i = 1; i < m_Slots.size(); ++i) {
        if (m_Slots[i].alive && m_Slots[i].inst.HasTag(tag)) {
            out.push_back(m_Slots[i].inst.Handle());
        }
    }
    return out;
}

bool DataModel::SaveSceneAtomic(const std::string& path) const {
    std::filesystem::path target(path);
    std::filesystem::path tmp = path + ".tmp";
    if (target.has_parent_path()) {
        std::error_code ec;
        std::filesystem::create_directories(target.parent_path(), ec);
    }
    {
        std::ofstream out(tmp, std::ios::binary);
        if (!out) return false;
        out << "PRISM_SCENE_V1\n";
        for (size_t i = 1; i < m_Slots.size(); ++i) {
            if (!m_Slots[i].alive) continue;
            const auto& inst = m_Slots[i].inst;
            out << inst.m_Handle.id << "|" << inst.m_Parent.id << "|"
                << inst.m_ClassName << "|" << inst.m_Name << "\n";
        }
        out.flush();
        if (!out.good()) return false;
    }
    std::error_code ec;
    std::filesystem::rename(tmp, target, ec);
    return !ec;
}

bool DataModel::LoadScene(const std::string& path) {
    std::ifstream in(path);
    if (!in) return false;
    std::string header;
    if (!std::getline(in, header) || header != "PRISM_SCENE_V1") return false;

    m_Slots.clear();
    m_Slots.resize(1);
    std::unordered_map<uint32_t, ObjectHandle> idMap;
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty()) continue;
        std::istringstream ss(line);
        std::string idStr, parStr, cls, name;
        if (!std::getline(ss, idStr, '|') || !std::getline(ss, parStr, '|') ||
            !std::getline(ss, cls, '|') || !std::getline(ss, name)) {
            continue;
        }
        uint32_t oldId = static_cast<uint32_t>(std::stoul(idStr));
        uint32_t oldPar = static_cast<uint32_t>(std::stoul(parStr));
        ObjectHandle parent = idMap.count(oldPar) ? idMap[oldPar] : ObjectHandle{};
        ObjectHandle h = CreateInstance(cls, name, parent);
        idMap[oldId] = h;
        if (cls == "DataModel") m_Root = h;
        else if (cls == "Workspace") m_Workspace = h;
    }
    return true;
}

} // namespace prism::dm

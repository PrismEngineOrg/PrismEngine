#pragma once
#include "Platform.h"
#include <string>
#include <unordered_map>
#include <vector>
#include <array>

class InputSystem {
public:
    void BindAction(const std::string& action, RawKey key) {
        m_Bindings[action].push_back(key);
    }

    void ClearBindings(const std::string& action) {
        m_Bindings[action].clear();
    }

    void Update(const IPlatform& platform) {
        m_PrevKeys = m_CurrKeys;
        for (size_t i = 0; i < static_cast<size_t>(RawKey::Count); ++i) {
            m_CurrKeys[i] = platform.IsRawKeyDown(static_cast<RawKey>(i));
        }
        m_PrevPointer = m_CurrPointer;
        m_CurrPointer = platform.GetRawPointer();
    }

    bool IsActionDown(const std::string& action) const {
        auto it = m_Bindings.find(action);
        if (it == m_Bindings.end()) return false;
        for (RawKey k : it->second) {
            if (m_CurrKeys[static_cast<size_t>(k)]) return true;
        }
        return false;
    }

    bool IsActionJustPressed(const std::string& action) const {
        auto it = m_Bindings.find(action);
        if (it == m_Bindings.end()) return false;
        for (RawKey k : it->second) {
            size_t idx = static_cast<size_t>(k);
            if (m_CurrKeys[idx] && !m_PrevKeys[idx]) return true;
        }
        return false;
    }

    bool IsActionJustReleased(const std::string& action) const {
        auto it = m_Bindings.find(action);
        if (it == m_Bindings.end()) return false;
        for (RawKey k : it->second) {
            size_t idx = static_cast<size_t>(k);
            if (!m_CurrKeys[idx] && m_PrevKeys[idx]) return true;
        }
        return false;
    }

    float GetAxis(const std::string& negativeAction, const std::string& positiveAction) const {
        float val = 0.0f;
        if (IsActionDown(negativeAction)) val -= 1.0f;
        if (IsActionDown(positiveAction)) val += 1.0f;
        return val;
    }

    RawPointerState GetPointer() const { return m_CurrPointer; }
    bool IsPointerJustPressed() const { return m_CurrPointer.primaryDown && !m_PrevPointer.primaryDown; }
    bool IsPointerJustReleased() const { return !m_CurrPointer.primaryDown && m_PrevPointer.primaryDown; }

private:
    std::array<bool, static_cast<size_t>(RawKey::Count)> m_CurrKeys{};
    std::array<bool, static_cast<size_t>(RawKey::Count)> m_PrevKeys{};
    std::unordered_map<std::string, std::vector<RawKey>> m_Bindings;
    RawPointerState m_CurrPointer{};
    RawPointerState m_PrevPointer{};
};

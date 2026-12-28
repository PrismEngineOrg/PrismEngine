#pragma once

#include "prism/anim/schema.hpp"
#include <cstdint>
#include <string_view>

namespace prism::anim {

/// Opaque handle to an engine object managed by IWorldBridge.
using ObjectHandle = uint64_t;
constexpr ObjectHandle kInvalidObject = 0;

/// Abstract interface between the animation VM and the host engine/ECS.
class IWorldBridge {
public:
    virtual ~IWorldBridge() = default;

    /// Look up an existing object by name/path. Returns kInvalidObject if not found.
    virtual ObjectHandle GetObject(std::string_view name) = 0;

    /// Create a new object of the given type and name.
    virtual ObjectHandle CreateObject(TypeId type, std::string_view name) = 0;

    /// Delete an object by handle.
    virtual void DeleteObject(ObjectHandle handle) = 0;

    /// Set a typed property on an object.
    virtual void SetProperty(ObjectHandle handle, PropId prop, const Value& value) = 0;

    /// Set a bone's transform on a Rig object.
    virtual void SetBoneTransform(ObjectHandle rigHandle,
                                  std::string_view boneName,
                                  PropId prop,
                                  const Value& value) = 0;
};

} // namespace prism::anim

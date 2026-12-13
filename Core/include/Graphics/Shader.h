#pragma once
#include "../Platform.h"
#include <string>

#if PRISM_ENABLE_SHADERS
class Shader {
public:
    Shader(IPlatform* platform, const ShaderDesc& desc);
    ~Shader();

    Shader(const Shader&) = delete;
    Shader& operator=(const Shader&) = delete;

    void Bind();
    void Unbind();
    void SetFloat(const char* name, float value);
    void SetVec4(const char* name, float x, float y, float z, float w);

    ShaderHandle GetHandle() const { return m_Handle; }
    bool IsValid() const { return m_Handle != INVALID_SHADER; }

private:
    IPlatform* m_Platform = nullptr;
    ShaderHandle m_Handle = INVALID_SHADER;
};
#endif

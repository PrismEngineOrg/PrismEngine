#include "Graphics/Shader.h"

#if PRISM_ENABLE_SHADERS
Shader::Shader(IPlatform* platform, const ShaderDesc& desc)
    : m_Platform(platform) {
    if (m_Platform) {
        m_Handle = m_Platform->CreateShader(desc);
    }
}

Shader::~Shader() {
    if (m_Platform && m_Handle != INVALID_SHADER) {
        m_Platform->DestroyShader(m_Handle);
        m_Handle = INVALID_SHADER;
    }
}

void Shader::Bind() {
    if (m_Platform && m_Handle != INVALID_SHADER) {
        m_Platform->BindShader(m_Handle);
    }
}

void Shader::Unbind() {
    if (m_Platform) {
        m_Platform->BindShader(INVALID_SHADER);
    }
}

void Shader::SetFloat(const char* name, float value) {
    if (m_Platform && m_Handle != INVALID_SHADER) {
        m_Platform->SetShaderUniformFloat(m_Handle, name, value);
    }
}

void Shader::SetVec4(const char* name, float x, float y, float z, float w) {
    if (m_Platform && m_Handle != INVALID_SHADER) {
        m_Platform->SetShaderUniformVec4(m_Handle, name, x, y, z, w);
    }
}
#endif

#pragma once
#include <iostream>
#include "Core/Containers.h"
#include "Utils.h"
#include "Core/Logger.h"

#include "Core/Resources/ShaderReference.h"

enum class EShaderStage {
	VERTEX = 1 << 0,
	FRAGMENT = 1 << 1,
	COMPUTE = 1 << 2,
	GEOMETRY = 1 << 3,
	TESSELATION_CONTROL = 1 << 4,
	TESSELATION_EVALUATION = 1 << 5,
	GRAPHICS_ALL = VERTEX | FRAGMENT | GEOMETRY | TESSELATION_CONTROL | TESSELATION_EVALUATION,
	ALL = 0x7FFFFFFF
};

inline EShaderStage operator|(EShaderStage a, EShaderStage b) {
	return static_cast<EShaderStage>(static_cast<u32>(a) | static_cast<u32>(b));
}

inline EShaderStage operator&(EShaderStage a, EShaderStage b) {
	return static_cast<EShaderStage>(static_cast<u32>(a) & static_cast<u32>(b));
}


enum class EShaderLanguage {
	GLSL, // OpenGL
	HLSL, // DirectX
	MSL, // Metal
	SPIRV // Vulkan
};

class Shader {
public:
	using Ptr = Ref<Shader>;

	static constexpr const char* CLASS_NAME = "Shader";

	explicit Shader();
	~Shader() = default;
	void LoadFromGLSL(const String& path, EShaderStage shaderStage);
	void LoadFromGLSLSource(const String& source, const String& name, EShaderStage shaderStage);
	void LoadFromReference(const ShaderReference& ref, const String& name, EShaderStage shaderStage);

	void AddMacroDefinition(const char* name, const char* value = nullptr);

	/**
	* 
	* Returns the SPIR-V bytecode of the shader
	* 
	* @return Constant reference to the SPIR-V bytecode
	* 
	*/
	const Vector<u32>& GetSPIRV() const { return this->m_spirvCode; }
	String GetGLSL(u32 nVersion = 450);

	/**
	* Returns the Shader's stage
	* 
	* @param Shader stage (EShaderStage)
	*/
	EShaderStage GetStage() const { return this->m_stage; }

	static Ptr
	CreateShared() {
		return CreateRef<Shader>();
	}
private:
	Vector<u32> m_spirvCode;

	String m_sourceGLSL;
	String m_filename;
	EShaderStage m_stage;

	Map<const char*, const char*> m_macros;

	Vector<u32> CompileGLSLToSPIRV(const String& source, const String& name, EShaderStage stage);
	String TranspileSPIRVToGLSL(const Vector<u32>& spirv, u32 nVersion);
};
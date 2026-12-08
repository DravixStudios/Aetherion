#pragma once
#include <map>

#include "Core/Containers.h" 

class ResourceManager {
public:
	ResourceManager() = default;

	bool IsTextureRegistered(const String& name) const;
	void RegisterTexture(const String& name, u32 nBindlessIndex);
	u32 GetTextureIndex(const String& name) const;

	static ResourceManager* GetInstance();
private:
	static ResourceManager* m_instance;

	Map<String, u32> m_textureIndices;
};
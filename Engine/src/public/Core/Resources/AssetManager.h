#pragma once
#include <iostream>
#include <variant>
#include <mutex>

#include "Core/Common.h"
#include "Utils.h"

#include "Core/Resources/MeshAsset.h"
#include "Core/Resources/TextureAsset.h"
#include "Core/Resources/SceneAsset.h"
#include "Core/Resources/MaterialAsset.h"

#include "Core/Resources/AssetHandle.h"
#include "Core/Memory/MemoryArena.h"

using AssetVariant = std::variant<MeshAsset, TextureAsset, SceneAsset, MaterialAsset>;

/* Asset version structure */
struct AssetVersion {
	u16 major = 1;
	u16 minor = 0;
	u16 patch = 0;

	AssetVersion() = default;
	constexpr AssetVersion(u16 maj, u16 min, u16 patch) : major(maj), minor(min), patch(patch) {}

	bool 
	operator==(const AssetVersion& other) const {
		return (this->major == other.major)
			&& (this->minor == other.minor) 
			&& (this->patch == other.patch);
	}

	bool 
	operator!=(const AssetVersion& other) const {
		return !(*this == other);
	}

	bool
	operator<(const AssetVersion& other) const {
		if (this->major != other.major) return this->major < other.major;
		if (this->minor != other.minor) return this->minor < other.minor;
		return this->patch < other.patch;
	}

	bool 
	operator>(const AssetVersion& other) const {
		return other < *this;
	}

	bool 
	operator<=(const AssetVersion& other) const {
		return !(*this > other);
	}

	bool 
	operator>=(const AssetVersion& other) const {
		return !(*this < other);
	}

	u64
	Serialize() const {
		return (static_cast<u64>(this->major) << 32)
			| (static_cast<u64>(this->minor) << 16)
			| static_cast<u64>(this->patch);
	}
	
	static constexpr AssetVersion 
	Deserialize(u64 nValue) {
		AssetVersion v = { };

		v.major = static_cast<u16>((nValue >> 32) & 0xFFFF);
		v.minor = static_cast<u16>((nValue >> 16) & 0xFFFF);
		v.patch = static_cast<u16>(nValue & 0xFFFF);

		return v;
	}
};

/* Different asset type versions */
static constexpr AssetVersion MESH_VERSION(1, 0, 0);
static constexpr AssetVersion TEXTURE_VERSION(1, 0, 0);
static constexpr AssetVersion MATERIAL_VERSION(1, 0, 0);
static constexpr AssetVersion GAMEOBJECT_VERSION(1, 0, 0);
static constexpr AssetVersion SCENE_VERSION(1, 0, 0);

inline static HashMap<EAssetType, AssetVersion> s_assetVersions = {
	{ EAssetType::MESH, MESH_VERSION },
	{ EAssetType::TEXTURE, TEXTURE_VERSION },
	{ EAssetType::MATERIAL, MATERIAL_VERSION },
	{ EAssetType::GAMEOBJECT, GAMEOBJECT_VERSION },
	{ EAssetType::SCENE, SCENE_VERSION }
};

/* File magic number */
static constexpr u32 MAGIC_NUMBER = 0x48544541; // AETH

class AssetManager {
public:
	DECLARE_ARENA_ALLOCATOR();

	AssetManager();

	~AssetManager() = default;

	bool SaveMesh(const String& filename, const MeshAsset& asset);

	bool SaveScene(const String& filename, const SceneAsset& asset);

	bool SaveMaterial(const String& filename, const MaterialAsset& asset);

	bool SaveTexture(const String& filename, const TextureAsset& asset);

	template<typename TAsset, typename THeader>
	AssetHandle ReadAsset(const String& filename, EAssetType expectedType);

	AssetHandle RegisterAsset(const String& path, EAssetType type);

	const AssetVariant& GetAsset(const AssetHandle& handle);

	bool ImportAsset(const String& path, const String& projectAssets);

	String GetAssetPath(const AssetHandle& handle);

	static AssetManager* GetInstance();
private:
	template<typename TAsset, typename THeader>
	AssetHandle
	ReadAssetData(const String& filename, std::ifstream& file, const THeader& header) {
		Logger::Error("AssetManager::ReadAssetData: Tried to read a non implemented asset type {}", filename);
		static_assert(sizeof(TAsset) == 0, "AssetManager::ReadAssetData: Tried to read a non implemented asset type");
		return AssetHandle{};
	}

	static AssetManager* m_instance;
	std::mutex m_cacheMutex;

	Map<AssetHandle, AssetVariant> m_assetCache;
	Map<AssetHandle, String> m_handleToPath;
};
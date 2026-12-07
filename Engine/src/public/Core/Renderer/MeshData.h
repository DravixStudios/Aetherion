#pragma once
#include "Utils.h"

#include "Core/Containers.h"
#include "Core/Renderer/Material.h"

#include "Math/Vector3.h"

struct TextureData {
	String name;
	Vector<Byte> data;
	u32 nWidth = 0;
	u32 nHeight = 0;
	bool bCompressed = false;
};

struct SubMeshData {
	Vector<Vertex> vertices;
	Vector<u32> indices;

	/**
	* Check if SubMes material data has specified flag
	* 
	* @param flag Material flag to check
	* 
	* @returns True if it has
	*/
	EMaterialFlags materialFlags;
	bool HasMaterialFlag(EMaterialFlags flag) {
		if ((this->materialFlags & flag) != static_cast<EMaterialFlags>(0)) {
			return true;
		}

		return false;
	}

	/* Material data */
	Vector4 albedoColor = Vector4{ 1.f, 1.f, 1.f, 1.f };
	float ao = 1.f;
	float roughness = .5f;
	float metallic = .5f;
	Vector4 emissiveColor = Vector4{ 0.f, 0.f, 0.f, 1.f };

	TextureData albedo;
	TextureData orm;
	TextureData emissive;
	TextureData normal;
};

struct MeshData {
	String name;
	Map<u32, SubMeshData> subMeshes;
	bool bLoaded = false;
};

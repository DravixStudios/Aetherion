#pragma once
#include "Core/Renderer/DescriptorSetLayout.h"
#include <memory>

struct DescriptorPoolSize {
	EDescriptorType type;
	u32 nDescriptorCount;
};

struct DescriptorPoolCreateInfo {
	u32 nMaxSets;
	Vector<DescriptorPoolSize> poolSizes;
	bool bUpdateAfterBind = false;
};

class DescriptorPool {
public:
	static constexpr const char* CLASS_NAME = "DescriptorPool";

	using Ptr = Ref<DescriptorPool>;

	DescriptorPool() = default;
	virtual ~DescriptorPool() = default;

	virtual void Create(const DescriptorPoolCreateInfo& createInfo) = 0;
	virtual void Reset() = 0;
};
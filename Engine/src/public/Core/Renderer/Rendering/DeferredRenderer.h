#pragma once
#include "Core/Renderer/Device.h"
#include "Core/Renderer/Swapchain.h"
#include "Core/Renderer/GraphicsContext.h"
#include "Core/Renderer/Rendering/RenderGraph.h"
#include "Core/Renderer/Rendering/GBuffer/GBufferManager.h"
#include "Core/Renderer/Rendering/Passes/CullingPass.h"
#include "Core/Renderer/Rendering/Passes/GBufferPass.h"
#include "Core/Renderer/Rendering/Passes/ShadowPass.h"
#include "Core/Renderer/Rendering/Passes/LightingPass.h"
#include "Core/Renderer/Rendering/Passes/SkyboxPass.h"
#include "Core/Renderer/Rendering/Passes/TonemapPass.h"
#include "Core/Renderer/Rendering/Passes/ImGuiPass.h"
#include "Core/Renderer/Rendering/Passes/BentNormalPass.h"
#include "Core/Renderer/Rendering/SunExtraction.h"
#include "Core/Renderer/Rendering/Sky/SkyAtmosphere.h"

#include "Core/Renderer/Rendering/IBL/IBLGenerator.h"
#include "Core/Renderer/CubemapUtils.h"

#include "Core/Renderer/MegaBuffer.h"
#include "Core/Renderer/SceneCollector.h"
#include "Core/Renderer/MeshUploader.h"

#include "Core/Renderer/GPUBuffer.h"

#include "Math/Quaternion.h"

#include <glm/glm.hpp>

class DeferredRenderer
{
  public:
	void Init(Ref<Device> device, Ref<Swapchain> swapchain, uint32_t nFramesInFlight, GLFWwindow *pWindow);
	void Resize(uint32_t nWidth, uint32_t nHeight, bool bImGuiCall = false);
	void Invalidate();

	void Render(
		Ref<GraphicsContext> context,
		Ref<Swapchain> swapchain,
		const CollectedDrawData &drawData,
		uint32_t nImgIdx);

	CullingPass &GetCullingPass()
	{
		return this->m_cullingPass;
	}
	GBufferPass &GetGBufferPass()
	{
		return this->m_gbuffPass;
	}
	LightingPass &GetLightingPass()
	{
		return this->m_lightingPass;
	}
	SkyboxPass &GetSkyboxPass()
	{
		return this->m_skyboxPass;
	}

	const Map<String, UploadedMesh> &GetUploadedMeshes() const
	{
		return this->m_uploadedMeshes;
	}

	void UploadMesh(const MeshData &meshData);
	void UnloadMesh(const String &name);
	void FinalizeMeshUploads()
	{
		this->m_meshUploader.FinalizeUploads();
	}
	MegaBuffer &GetMegaBuffer()
	{
		return this->m_megaBuffer;
	}

	void
	SetOnSceneSaveCallback(ImGuiPass::OnSceneSaveCallback callback)
	{
		this->m_imguiPass.SetOnSceneSaveCallback(callback);
	}

	void
	SetOnDropToViewportCallback(ImGuiPass::OnDropToViewport callback)
	{
		this->m_imguiPass.SetOnDropToViewport(callback);
	}

  private:
	Ref<Device> m_device;
	RenderGraph m_graph;

	CullingPass m_cullingPass;

	GBufferPass m_gbuffPass;
	ShadowPass m_shadowPass;
	LightingPass m_lightingPass;
	SkyboxPass m_skyboxPass;
	TonemapPass m_tonemapPass;
	ImGuiPass m_imguiPass;
	BentNormalPass m_bentNormalPass;

	SkyAtmosphere m_skyAtmosphere;

	IBLGenerator m_iblGen;
	SunExtraction m_sunExtraction;

	Ref<GPUBuffer> m_indirectBuffer;
	Ref<GPUBuffer> m_countBuffer;

	uint32_t m_nFramesInFlight = 0;

	Ref<DescriptorPool> m_bindlessPool;
	Ref<DescriptorSetLayout> m_bindlessLayout;
	Ref<DescriptorSet> m_bindlessSet;
	Ref<Sampler> m_defaultSampler;

	MegaBuffer m_megaBuffer;
	MeshUploader m_meshUploader;
	Map<String, UploadedMesh> m_uploadedMeshes;

	Ref<DescriptorPool> m_scenePool;
	Ref<DescriptorSetLayout> m_sceneSetLayout;
	Vector<Ref<DescriptorSet>> m_sceneSets;

	Ref<GPUTexture> m_skybox;
	Ref<ImageView> m_skyboxView;
	Ref<Sampler> m_cubeSampler;

	Ref<GPUBuffer> m_sqVBO;
	Ref<GPUBuffer> m_sqIBO;

	/*
		BEGIN DEPRECATION

		Descriptor sets are deprecated now.
		Please use DescriptorHeaps instead.
		Easier to use and safer between
		render backends
	*/
	Ref<DescriptorSetLayout> m_skyboxSetLayout;
	Ref<DescriptorPool> m_skyboxPool;
	Ref<DescriptorSet> m_skyboxSet;
	/* END DEPRECATION */
	Ref<DescriptorHeap> m_shaderHeap;
	Ref<DescriptorHeap> m_samplerHeap;

	DescriptorAllocation m_skyboxAlloc;
	DescriptorAllocation m_depthAlloc;
	DescriptorAllocation m_cubeSamplerAlloc;

	Vector3 m_sunDirection = Vector3(1.f);

	GLFWwindow *m_pWindow = nullptr;

	bool m_bIBLGenerated = false;
	bool m_bSunBelowHorizon = false;

	void UploadSceneData(const CollectedDrawData &data, uint32_t nFrameIdx);
	void CreateBindlessResources();
	void CreateSceneDescriptors();

	void CreateSkyboxDescriptors();
	void UpdateSkyboxDescriptor();

	void CreateDescriptorHeaps();

	void UpdateSceneDescriptors(uint32_t nImgIdx);
	void LoadSkybox();
	void CreateScreenquadBuffer();
};
#include "Core/Renderer/Rendering/Passes/SkyboxPass.h"

/**
 * Skybox pass initialization
 */
void SkyboxPass::Init(Ref<Device> device)
{
	m_device = device;
}

/**
 * Skybox pass initialization
 *
 * @param device Logical device
 * @param nFramesInFlight Frames in flight count
 */
void SkyboxPass::Init(Ref<Device> device, uint32_t nFramesInFlight)
{
	m_device = device;
	m_nFramesInFlight = nFramesInFlight;

	/* Create a ring buffer for our camera data */
	const uint32_t nCamDataSize = sizeof(SkyboxCamera);
	const uint32_t nAligned = NextPowerOf2(nCamDataSize);

	RingBufferCreateInfo buffInfo = {};
	buffInfo.nAlignment = nAligned;
	buffInfo.nBufferSize = m_nFramesInFlight * nAligned;
	buffInfo.nFramesInFlight = m_nFramesInFlight;
	buffInfo.usage = EBufferUsage::UNIFORM_BUFFER;

	m_camBuff = m_device->CreateRingBuffer(buffInfo);
}

/**
 * Skybox node setup
 */
void SkyboxPass::SetupNode(RenderGraphBuilder &builder)
{
	builder.ReadTexture(m_input.depth);
	builder.UseColorOutput(m_input.hdrOutput, EImageLayout::SHADER_READ_ONLY, EAttachmentLoadOp::LOAD);
	builder.SetDimensions(m_nWidth, m_nHeight);
}

/**
 * Executes skybox pass node
 */
void SkyboxPass::Execute(Ref<GraphicsContext> context, RenderGraphContext &graphCtx, uint32_t nFrameIndex)
{
	context->BindPipeline(m_pipeline);

	m_camBuff->Reset(nFrameIndex);

	SkyboxCamera camData = {};
	camData.inverseView = GPUMath::Transpose(GPUMath::AffineInverse(m_view));
	camData.inverseProj = GPUMath::Transpose(GPUMath::Inverse(m_proj));
	camData.camPos = m_cameraPosition;
	camData.nSampleCount = static_cast<uint32_t>(m_sampleCount);

	uint32_t nCamDataSize = 0;
	void *pCamData = m_camBuff->Allocate(sizeof(SkyboxCamera), nCamDataSize);
	memcpy(pCamData, &camData, sizeof(SkyboxCamera));

	const Viewport vp{0.f, 0.f, static_cast<float>(m_nWidth), static_cast<float>(m_nHeight), 0.f, 1.f};

	context->SetViewport(vp);
	context->SetScissor({{0, 0}, {m_nWidth, m_nHeight}});

	context->BindDescriptorHeaps({m_shaderHeap, m_samplerHeap});
	context->BindConstantBufferView(m_cameraAllocs[nFrameIndex]);
	context->BindShaderResourceView(m_skyboxAlloc);
	context->BindShaderResourceView(m_depthAlloc);
	context->BindSampler(m_cubeSamplerAlloc);

	context->BindVertexBuffers({m_vertexBuffer});
	context->BindIndexBuffer(m_indexBuffer);

	context->DrawIndexed(m_nIndexCount, 1, 0, 0, 0);
}

/**
 * Sets skybox pass data
 */
void SkyboxPass::SetSkyboxData(
	Ref<DescriptorHeap> shaderHeap,
	Ref<DescriptorHeap> samplerHeap,
	const DescriptorAllocation skyboxAlloc,
	const DescriptorAllocation depthAlloc,
	const DescriptorAllocation cubeSamplerAlloc,
	Ref<GPUBuffer> vertexBuffer,
	Ref<GPUBuffer> indexBuffer,
	uint32_t nIndexCount)
{
	m_shaderHeap = shaderHeap;
	m_samplerHeap = samplerHeap;
	m_skyboxAlloc = skyboxAlloc;
	m_depthAlloc = depthAlloc;
	m_cubeSamplerAlloc = cubeSamplerAlloc;
	m_vertexBuffer = vertexBuffer;
	m_indexBuffer = indexBuffer;
	m_nIndexCount = nIndexCount;

	if (m_device && !m_pipeline)
	{
		CreateDescriptors();
		CreatePipeline();
	}
}

/**
 * Creates skybox pass descriptors
 */
void SkyboxPass::CreateDescriptors()
{
	const u32 nCameraDataSize = sizeof(SkyboxCamera);
	const u32 nCameraFrameSize = m_camBuff->GetPerFrameSize();

	m_cameraAllocs.reserve(m_nFramesInFlight);
	for (u32 frameIt = 0; frameIt < m_nFramesInFlight; ++frameIt)
	{
		// Create allocation
		DescriptorAllocation alloc = m_shaderHeap->Allocate();
		m_cameraAllocs.push_back(alloc);

		CBVInfo cbv = {};
		cbv.bufferLocation = m_camBuff->GetGPUVirtualAddress();
		cbv.nOffset = frameIt * nCameraFrameSize;
		cbv.nSizeInBytes = nCameraDataSize;
		ASSERT(cbv.IsValid());

		m_shaderHeap->Write(alloc, cbv);
	}

	m_shaderHeap->Flush();

#if 0
	/* Descriptor set layout */
	DescriptorSetLayoutBinding binding = {};
	binding.descriptorType = EDescriptorType::UNIFORM_BUFFER_DYNAMIC;
	binding.nBinding = 0;
	binding.nDescriptorCount = 1;
	binding.stageFlags = EShaderStage::FRAGMENT;

	DescriptorSetLayoutCreateInfo layoutInfo = {};
	layoutInfo.bindings = Vector{binding};

	m_camSetLayout = m_device->CreateDescriptorSetLayout(layoutInfo);

	/* Descriptor pool */
	DescriptorPoolSize poolSize = {};
	poolSize.nDescriptorCount = 1;
	poolSize.type = EDescriptorType::UNIFORM_BUFFER_DYNAMIC;

	DescriptorPoolCreateInfo poolInfo = {};
	poolInfo.poolSizes = Vector{poolSize};
	poolInfo.nMaxSets = 1;

	m_camPool = m_device->CreateDescriptorPool(poolInfo);

	/* Allocate and write descriptor set */
	m_camSet = m_device->CreateDescriptorSet(m_camPool, m_camSetLayout);

	DescriptorBufferInfo buffInfo = {};
	buffInfo.buffer = m_camBuff->GetBuffer();
	buffInfo.nOffset = 0;
	buffInfo.nRange = 0;

	m_camSet->WriteBuffer(0, 0, buffInfo);
	m_camSet->UpdateWrites();
#endif
}

/**
 * Creates skybox pipeline
 */
void SkyboxPass::CreatePipeline()
{
	PipelineLayoutCreateInfo plInfo = {};
	//plInfo.setLayouts = {m_skyboxSetLayout, m_camSetLayout};
	plInfo.heaps = { m_shaderHeap, m_samplerHeap };

	m_pipelineLayout = m_device->CreatePipelineLayout(plInfo);

	/* Compile shaders */
	Ref<Shader> vertexShader = Shader::CreateShared();
	vertexShader->LoadFromGLSL("shaders/SkyboxPass.vert", EShaderStage::VERTEX);

	Ref<Shader> pixelShader = Shader::CreateShared();
	pixelShader->LoadFromGLSL("shaders/SkyboxPass.frag", EShaderStage::FRAGMENT);

	/* Create graphics pipeline */
	GraphicsPipelineCreateInfo pipelineInfo = {};
	pipelineInfo.shaders = {vertexShader, pixelShader};

	/* Vertex bindings */
	pipelineInfo.vertexBindings = {
		{0, sizeof(ScreenQuadVertex), false}};

	pipelineInfo.vertexAttributes = {
		{0, 0, GPUFormat::RGB32_FLOAT, offsetof(ScreenQuadVertex, position)},
		{1, 0, GPUFormat::RG32_FLOAT, offsetof(ScreenQuadVertex, texCoord)}};

	/* Multisampling */
	pipelineInfo.multisampleState.nSampleCount = 4;

	/* Rasterization */
	pipelineInfo.rasterizationState.cullMode = ECullMode::NONE;
	pipelineInfo.rasterizationState.frontFace = EFrontFace::COUNTER_CLOCKWISE;

	/* Depth */
	pipelineInfo.depthStencilState.bDepthTestEnable = false;
	pipelineInfo.depthStencilState.bDepthWriteEnable = false;
	pipelineInfo.depthStencilState.depthCompareOp = ECompareOp::NEVER;

	/* Color blend (1 attachment, no blending) */
	ColorBlendAttachment colorBlend = {};
	colorBlend.bBlendEnable = false;
	colorBlend.bWriteR = colorBlend.bWriteG = colorBlend.bWriteB = colorBlend.bWriteA = true;

	ColorBlendState colorBlendState = {};
	colorBlendState.attachments.push_back(colorBlend);

	pipelineInfo.colorBlendState = colorBlendState;

	/* Create a compatible render pass */
	RenderPassCreateInfo rpInfo = {};
	rpInfo.dependencies = GetDefaultSubpassDependencies(false);

	AttachmentDescription colorAttachment = {};
	colorAttachment.format = GPUFormat::RGBA16_FLOAT;
	colorAttachment.sampleCount = ESampleCount::SAMPLE_4;
	colorAttachment.initialLayout = EImageLayout::COLOR_ATTACHMENT;
	colorAttachment.finalLayout = EImageLayout::COLOR_ATTACHMENT;
	colorAttachment.loadOp = EAttachmentLoadOp::LOAD;
	colorAttachment.storeOp = EAttachmentStoreOp::STORE;
	colorAttachment.stencilLoadOp = EAttachmentLoadOp::DONT_CARE;
	colorAttachment.stencilStoreOp = EAttachmentStoreOp::DONT_CARE;

	rpInfo.attachments.push_back(colorAttachment);

	SubpassDescription subpass = {};
	subpass.colorAttachments = {
		{0, EImageLayout::COLOR_ATTACHMENT}};
	subpass.bHasDepthStencil = false;

	rpInfo.subpasses = {subpass};

	m_compatRenderPass = m_device->CreateRenderPass(rpInfo);

	pipelineInfo.colorFormats = {
		GPUFormat::RGBA16_FLOAT};

	pipelineInfo.renderPass = m_compatRenderPass;
	pipelineInfo.nSubpass = 0;
	pipelineInfo.pipelineLayout = m_pipelineLayout;

	m_pipeline = m_device->CreateGraphicsPipeline(pipelineInfo);
}
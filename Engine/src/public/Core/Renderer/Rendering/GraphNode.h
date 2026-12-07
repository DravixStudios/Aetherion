#pragma once
#include "Core/Containers.h"
#include "Core/Renderer/GraphicsContext.h"
#include "Core/Renderer/RenderPass.h"
#include "Core/Renderer/Framebuffer.h"
#include "Core/Renderer/Rendering/ResourceHandle.h"

#include <functional>

class RenderGraphContext;

struct GraphNode {
	const char* name = nullptr;

	Vector<TextureHandle> colorOutputs;
	Vector<EImageLayout> colorFinalLayouts;
	Vector<EAttachmentLoadOp> colorLoadOps;
	TextureHandle depthOutput;
	EImageLayout depthFinalLayout = EImageLayout::DEPTH_STENCIL_ATTACHMENT;
	EAttachmentLoadOp depthLoadOp = EAttachmentLoadOp::CLEAR;
	bool bHasDepth = false;
	Vector<TextureHandle> textureInputs;

	Ref<RenderPass> renderPass;
	Ref<Framebuffer> framebuffer;

	u32 nWidth = 0;
	u32 nHeight = 0;

	bool bIsComputeOnly = false;

	std::function<void(Ref<GraphicsContext>, RenderGraphContext&)> execute;

	Vector<u32> dependsOn; // Indices of the nodes that depends on
};
#version 450
#extension GL_EXT_shader_explicit_arithmetic_types_int64 : require
#extension GL_EXT_buffer_reference : require
#extension GL_EXT_nonuniform_qualifier : require
#extension GL_EXT_samplerless_texture_functions : require

layout(location = 0) in vec2 inUVs;

layout(location = 0) out vec4 finalImage;

layout(buffer_reference, std140, buffer_reference_align = 16)
readonly buffer ConstantBuffer
{
    mat4 inverseView;
    mat4 inverseProj;
    vec3 cameraPosition;
    uint sampleCount;
};

layout(buffer_reference, std430, buffer_reference_align = 8)
readonly buffer IndirectionTable
{
    uint64_t addresses[];
};

// All SAMPLED_IMAGE views share binding 0 in set 0 (aliased by dimension/multisample type)
layout(set = 0, binding = 0) uniform texture2D SRVs2D[];
layout(set = 0, binding = 0) uniform textureCube SRVsCube[];
layout(set = 0, binding = 0) uniform texture2DMS SRVsMS[];
layout(set = 0, binding = 1, rgba16f) uniform image2D UAVs[];
layout(set = 1, binding = 0) uniform sampler Samplers[];

struct HeapData
{
    uint64_t indirectionTable;
    uint64_t samplerIndirectionTable;
    uint CBVs[8];
    uint SRVs[8];
    uint UAVs[8];
    uint Samplers[4];
};

layout(push_constant) uniform PushConstants
{
    HeapData heapData;
} pc;

ConstantBuffer GetCBV(uint slot)
{
    IndirectionTable table = IndirectionTable(pc.heapData.indirectionTable);
    uint64_t address = table.addresses[pc.heapData.CBVs[slot]];
    return ConstantBuffer(address);
}

vec4 SampleCube(uint srvSlot, uint samplerSlot, vec3 dir)
{
    uint texIdx = pc.heapData.SRVs[srvSlot];
    uint sampIdx = pc.heapData.Samplers[samplerSlot];
    return texture(
        samplerCube(SRVsCube[nonuniformEXT(texIdx)], Samplers[nonuniformEXT(sampIdx)]),
        dir);
}

vec4 LoadMS(uint srvSlot, ivec2 coord, int sampleIdx)
{
    uint texIdx = pc.heapData.SRVs[srvSlot];
    return texelFetch(SRVsMS[nonuniformEXT(texIdx)], coord, sampleIdx);
}

void main()
{
    ConstantBuffer camData = GetCBV(0);
    ivec2 p = ivec2(gl_FragCoord.xy);
    vec2 uv = inUVs;

    vec4 clipPos = vec4(uv.x * 2.0 - 1.0, (1.0 - uv.y) * 2.0 - 1.0, 1.0, 1.0);
    vec4 viewPos = camData.inverseProj * clipPos;
    viewPos /= viewPos.w;

    vec4 worldPos = camData.inverseView * viewPos;
    vec3 dir = normalize(worldPos.xyz - camData.cameraPosition);
    dir.x = -dir.x;

    vec3 color = SampleCube(0, 0, dir).rgb;

    uint skyMask = 0;
    uint totalSkySamples = 0;
    for (uint s = 0; s < camData.sampleCount; ++s)
    {
        float subpixelDepth = LoadMS(1, p, int(s)).r;
        if (subpixelDepth >= 1.0 - 0.00001)
        {
            skyMask |= (1u << s);
            totalSkySamples++;
        }
    }

    if (totalSkySamples == 0)
    {
        discard;
    }

    gl_SampleMask[0] = int(skyMask);
    finalImage = vec4(color, 1.0);
}

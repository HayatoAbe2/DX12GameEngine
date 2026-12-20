#include "Instance.hlsli"

struct TransformationMatrix
{
    float32_t4x4 WVP;
    float32_t4x4 World;
    float32_t4x4 WorldInverseTranspose;
    float32_t4 Color;
    float32_t4 UVTransform; // xy: UVスケール、zw: UVオフセット
};
StructuredBuffer<TransformationMatrix> gTransformationMatrices : register(t1);

struct VertexShaderInput
{
    float32_t4 position : POSITION0;
    float32_t2 texcoord : TEXCOORD0;
    float32_t3 normal : NORMAL0;
};

VertexShaderOutput main(VertexShaderInput input, uint32_t instanceId : SV_InstanceID)
{
    VertexShaderOutput output;
    output.position = mul(input.position, gTransformationMatrices[instanceId].WVP);
    output.texcoord = input.texcoord * gTransformationMatrices[instanceId].UVTransform.xy + gTransformationMatrices[instanceId].UVTransform.zw;
    output.normal = normalize(mul(input.normal, (float32_t3x3) gTransformationMatrices[instanceId].WorldInverseTranspose));
    output.worldPosition = mul(input.position, gTransformationMatrices[instanceId].World).xyz;
    output.color = gTransformationMatrices[instanceId].Color;
    return output;
}
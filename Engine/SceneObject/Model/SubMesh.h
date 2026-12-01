#pragma once
#include <d3d12.h>
#include <wrl.h>
#include <cstdint>
#include <vector>
#include "Engine/Graphics/GPUData/VertexData.h"
#include "Skeleton.h"
#include <memory>

class DescriptorSlot;

struct SkinningInformation {
	uint32_t numVertices;
};

struct SubMeshRuntime {
	// ComputeShader出力
	Microsoft::WRL::ComPtr<ID3D12Resource> outputVertexBuffer_;
	D3D12_VERTEX_BUFFER_VIEW outputVBV_;
	uint32_t outputVertexUAVIndex;
	// 出力VBのUAV(破棄時に解放される)
	std::shared_ptr<DescriptorSlot> outputVertexUAVSlot;

	// 現在ResourceState
	D3D12_RESOURCE_STATES outputVertexBufferState = D3D12_RESOURCE_STATE_COMMON;
};

struct SubMeshData {
	std::vector<VertexData> vertices_{};
	Microsoft::WRL::ComPtr<ID3D12Resource> vertexBuffer_ = nullptr;
	D3D12_VERTEX_BUFFER_VIEW vertexBufferView_{};
	int materialIndex_ = -1;

	std::vector<uint32_t> indices_{};
	Microsoft::WRL::ComPtr<ID3D12Resource> indexBuffer_ = nullptr;
	D3D12_INDEX_BUFFER_VIEW ibv_{};

	// skinning
	std::vector<VertexInfluence> influences_;
	Microsoft::WRL::ComPtr<ID3D12Resource> influenceResource_;
	uint32_t influenceSRVIndex_ = 0;

	// ComputeShader入力
	uint32_t inputVertexSRVIndex;
	Microsoft::WRL::ComPtr<ID3D12Resource> skinningInformationBuffer;
};
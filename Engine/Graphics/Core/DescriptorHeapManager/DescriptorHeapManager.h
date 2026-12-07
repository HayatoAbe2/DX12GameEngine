#pragma once
#include <d3d12.h>
#include <wrl.h>
#include <cstdint>
#include <vector>
class DescriptorHeapManager {
public:

	/// <summary>
	/// 初期化
	/// </summary>
	/// <param name="device">デバイス</param>
	void Initialize(ID3D12Device* device);

	/// <summary>
	/// DescriptorHeap作成
	/// </summary>
	/// <param name="device"></param>
	/// <param name="heapType"></param>
	/// <param name="numDescriptors"></param>
	/// <param name="shaderVisible"></param>
	/// <returns></returns>
	Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> CreateDescriptorHeap(ID3D12Device* device, D3D12_DESCRIPTOR_HEAP_TYPE heapType, UINT numDescriptors, bool shaderVisible);

	/// <summary>
	/// ハンドルを計算
	/// </summary>
	/// <param name="descriptorHeap"></param>
	/// <param name="descriptorSize"></param>
	/// <param name="index"></param>
	/// <returns></returns>
	D3D12_CPU_DESCRIPTOR_HANDLE GetCPUDescriptorHandle(ID3D12DescriptorHeap* descriptorHeap, uint32_t descriptorSize, uint32_t index);
	D3D12_GPU_DESCRIPTOR_HANDLE GetGPUDescriptorHandle(ID3D12DescriptorHeap* descriptorHeap, uint32_t descriptorSize, uint32_t index);

	/// <summary>
	/// DescriptorHeap取得
	/// </summary>
	/// <returns></returns>
	Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> GetRTVHeap() { return rtvDescriptorHeap_; }
	Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> GetDSVHeap() { return dsvDescriptorHeap_; }

	// サイズ
	uint32_t GetRTVHeapSize() { return descriptorSizeRTV_; }
	uint32_t GetDSVHeapSize() { return descriptorSizeDSV_; }

	// 固定で使うRTVの数(SwapChain2 + RenderTexture2 + SceneView + OutlineMask)。先頭から順に使う
	static constexpr uint32_t kFixedRTVCount = 6;
	// 固定で使うDSVの数(メイン画面の深度)
	static constexpr uint32_t kFixedDSVCount = 1;
	// 後から確保できるRTV・DSVの数(レンダーテクスチャ用)
	static constexpr uint32_t kMaxExtraRenderTargetCount = 32;

	// 固定分の後ろからRTV・DSVを確保・解放する(番号はヒープ先頭からの位置)
	uint32_t AllocateRTV() { return rtvAllocator_.Allocate(); }
	void FreeRTV(uint32_t index) { rtvAllocator_.Free(index); }
	uint32_t AllocateDSV() { return dsvAllocator_.Allocate(); }
	void FreeDSV(uint32_t index) { dsvAllocator_.Free(index); }

	// 番号からハンドルを取得
	D3D12_CPU_DESCRIPTOR_HANDLE GetRTVHandle(uint32_t index) { return GetCPUDescriptorHandle(rtvDescriptorHeap_.Get(), descriptorSizeRTV_, index); }
	D3D12_CPU_DESCRIPTOR_HANDLE GetDSVHandle(uint32_t index) { return GetCPUDescriptorHandle(dsvDescriptorHeap_.Get(), descriptorSizeDSV_, index); }
private:
	/// <summary>
	/// ヒープの番号の確保(解放した番号は再利用する)
	/// </summary>
	struct IndexAllocator {
		uint32_t next = 0;
		uint32_t max = 0;
		std::vector<uint32_t> freeList;

		uint32_t Allocate();
		void Free(uint32_t index) { freeList.push_back(index); }
	};
	IndexAllocator rtvAllocator_{ .next = kFixedRTVCount, .max = kFixedRTVCount + kMaxExtraRenderTargetCount };
	IndexAllocator dsvAllocator_{ .next = kFixedDSVCount, .max = kFixedDSVCount + kMaxExtraRenderTargetCount };


	// RTV
	Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> rtvDescriptorHeap_ = nullptr;
	// DSV
	Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> dsvDescriptorHeap_ = nullptr;

	// 各DescriptorHeapのサイズ
	uint32_t descriptorSizeRTV_;
	uint32_t descriptorSizeDSV_;
};


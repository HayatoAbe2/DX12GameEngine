#pragma once
#include <wrl.h>
#include <cstdint>
#include <d3d12.h>
#include <vector>
#include <memory>

class DescriptorHeapManager;

/// <summary>
/// 確保したディスクリプタの所有者
/// 最後の参照(shared_ptr)が消えたときに解放予約する
/// </summary>
class DescriptorSlot {
public:
	DescriptorSlot(std::weak_ptr<std::vector<uint32_t>> pendingFree, uint32_t index) :
		pendingFree_(std::move(pendingFree)), index_(index) {}
	~DescriptorSlot() {
		// SRVManagerが先に破棄されていたら何もしない
		if (auto pending = pendingFree_.lock()) {
			pending->push_back(index_);
		}
	}
	DescriptorSlot(const DescriptorSlot&) = delete;
	DescriptorSlot& operator=(const DescriptorSlot&) = delete;

	uint32_t GetIndex() const { return index_; }

private:
	std::weak_ptr<std::vector<uint32_t>> pendingFree_;
	uint32_t index_;
};

class SRVManager {
public:
	// 初期化
	void Initialize(DescriptorHeapManager* descHeapManager, ID3D12Device* device);

	// 描画前
	void PreDraw(const Microsoft::WRL::ComPtr<ID3D12GraphicsCommandList>& commandList);

	// メモリ確保(解放は自分でFreeを呼ぶ)
	uint32_t Allocate();
	// メモリ確保(戻り値の参照がすべて消えたら自動で解放)
	std::shared_ptr<DescriptorSlot> AllocateSlot();
	// 解放(GPUが使用中の可能性があるので、実際の再利用はFlushPendingFree後)
	void Free(uint32_t index);
	// 解放予約を確定する(GPUの完了待ち後に呼ぶ)
	void FlushPendingFree();

	// 使用中のディスクリプタ数(デバッグ表示用)
	uint32_t GetUsedCount() const { return useIndex_ - uint32_t(freeList_.size()) - uint32_t(pendingFree_->size()); }
	uint32_t GetMaxCount() const { return kMaxSRVCount_; }

	// SRV生成
	void CreateTextureSRV(uint32_t srvIndex, ID3D12Resource* pResource, DXGI_FORMAT format, UINT mipLevels, bool isCubemap);
	void CreateStructuredBufferSRV(uint32_t srvIndex, ID3D12Resource* pResource, UINT numElements, UINT structureByteStride);
	void CreateRenderTextureSRV(uint32_t srvIndex, Microsoft::WRL::ComPtr<ID3D12Resource> renderTextureResource);
	void CreateDepthSRV(uint32_t srvIndex, Microsoft::WRL::ComPtr<ID3D12Resource> depthStencilResource);
	
	// UAV生成
	void CreateStructuredBufferUAV(uint32_t index, ID3D12Resource* pResource, UINT numElements, UINT structureByteStride);

	D3D12_CPU_DESCRIPTOR_HANDLE GetCPUHandle(uint32_t index);
	D3D12_GPU_DESCRIPTOR_HANDLE GetGPUHandle(uint32_t index);


	/// <summary>
	/// DescriptorHeap取得
	/// </summary>
	/// <returns></returns>
	Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> GetHeap() { return descriptorHeap_; }

	// サイズ
	uint32_t GetSRVHeapSize() { return descriptorSize_; }

private:
	DescriptorHeapManager* descHeapManager_ = nullptr;
	ID3D12Device* device_ = nullptr;

	// SRVディスクリプタヒープ
	Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> descriptorHeap_ = nullptr;

	// DescriptorHeapのサイズ
	uint32_t descriptorSize_;

	// 最大数
	const uint32_t kMaxSRVCount_ = 32768;

	// 次のindex
	uint32_t useIndex_ = 0;

	std::vector<uint32_t> freeList_;

	// 解放予約(このフレームのGPU処理が終わるまで再利用しない)
	std::shared_ptr<std::vector<uint32_t>> pendingFree_ = std::make_shared<std::vector<uint32_t>>();
};


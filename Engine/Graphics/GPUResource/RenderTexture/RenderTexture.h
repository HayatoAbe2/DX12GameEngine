#pragma once
#include "Engine/Graphics/Core/DirectXContext/DirectXContext.h"
#include "Engine/Math/MathUtils.h"
#include <d3d12.h>
#include <wrl.h>
#include <cstdint>
#include <memory>

class DescriptorSlot;

/// <summary>
/// 画面外の描画先(カラー + 深度)。エディタのプレビューや武器アイコンの土台
/// 作成は RenderContext::CreateRenderTexture、描画は RenderContext::BeginRenderTexture / EndRenderTexture の間で行う
/// 描いた結果は GetSRVHandle をスプライトや ImGui::Image に渡して表示する
/// </summary>
class RenderTexture {
public:
	RenderTexture() = default;
	~RenderTexture();
	RenderTexture(const RenderTexture&) = delete;
	RenderTexture& operator=(const RenderTexture&) = delete;

	/// <summary>
	/// 作成
	/// </summary>
	/// <param name="dxContext">DirectXContext</param>
	/// <param name="width">幅(px)</param>
	/// <param name="height">高さ(px)</param>
	/// <param name="clearColor">描画開始時にクリアする色(sRGBではなく、シェーダーと同じ色空間)</param>
	void Initialize(DirectXContext* dxContext, uint32_t width, uint32_t height, const Vector4& clearColor);

	// SRV(表示用)
	uint32_t GetSRVIndex() const;
	D3D12_GPU_DESCRIPTOR_HANDLE GetSRVHandle() const { return srvHandle_; }

	// サイズ
	uint32_t GetWidth() const { return width_; }
	uint32_t GetHeight() const { return height_; }
	// 縦横比(カメラの射影行列を作るときに使う)
	float GetAspect() const { return float(width_) / float(height_); }

	// クリア色
	const Vector4& GetClearColor() const { return clearColor_; }
	void SetClearColor(const Vector4& color) { clearColor_ = color; }

	// 以下はDirectXContextが描画先を切り替えるときに使う
	ID3D12Resource* GetColorResource() const { return colorResource_.Get(); }
	D3D12_RESOURCE_STATES& GetColorState() { return colorState_; }
	D3D12_CPU_DESCRIPTOR_HANDLE GetRTVHandle() const { return rtvHandle_; }
	D3D12_CPU_DESCRIPTOR_HANDLE GetDSVHandle() const { return dsvHandle_; }
	const D3D12_VIEWPORT& GetViewport() const { return viewport_; }
	const D3D12_RECT& GetScissorRect() const { return scissorRect_; }

private:
	// リソース作成
	void CreateColorResource(ID3D12Device* device);
	void CreateDepthResource(ID3D12Device* device);

	// 解放(GPUが使い終わるまで、DirectXContextの解放待ちリストに預ける)
	void Release();

	uint32_t width_ = 0;
	uint32_t height_ = 0;
	Vector4 clearColor_{};

	// カラー
	Microsoft::WRL::ComPtr<ID3D12Resource> colorResource_;
	D3D12_RESOURCE_STATES colorState_ = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
	// 深度(常にDEPTH_WRITE)
	Microsoft::WRL::ComPtr<ID3D12Resource> depthResource_;

	// ディスクリプタ
	uint32_t rtvIndex_ = 0;
	uint32_t dsvIndex_ = 0;
	D3D12_CPU_DESCRIPTOR_HANDLE rtvHandle_{};
	D3D12_CPU_DESCRIPTOR_HANDLE dsvHandle_{};
	std::shared_ptr<DescriptorSlot> srvSlot_;	// 参照が消えると自動で解放予約される
	D3D12_GPU_DESCRIPTOR_HANDLE srvHandle_{};

	D3D12_VIEWPORT viewport_{};
	D3D12_RECT scissorRect_{};

	// 解放待ちリスト(DirectXContextが先に終了していたら直接解放する)
	std::weak_ptr<DirectXContext::DeferredReleaseList> releaseList_;
};

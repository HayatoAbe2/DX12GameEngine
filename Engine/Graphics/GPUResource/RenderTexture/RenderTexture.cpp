#include "RenderTexture.h"
#include <cassert>

namespace {
	// カラーは通常の描画先(PSO)と同じ形式
	constexpr DXGI_FORMAT kColorFormat = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
	constexpr DXGI_FORMAT kDepthFormat = DXGI_FORMAT_D24_UNORM_S8_UINT;
}

RenderTexture::~RenderTexture() {
	Release();
}

void RenderTexture::Initialize(DirectXContext* dxContext, uint32_t width, uint32_t height, const Vector4& clearColor) {
	assert(dxContext);
	assert(width > 0 && height > 0);

	// 作り直しに対応
	Release();

	width_ = width;
	height_ = height;
	clearColor_ = clearColor;
	releaseList_ = dxContext->GetDeferredReleaseList();

	auto device = dxContext->GetDeviceManager()->GetDevice().Get();
	auto heapManager = dxContext->GetDescriptorHeapManager();
	auto srvManager = dxContext->GetSRVManager();

	CreateColorResource(device);
	CreateDepthResource(device);

	// RTV
	rtvIndex_ = heapManager->AllocateRTV();
	rtvHandle_ = heapManager->GetRTVHandle(rtvIndex_);
	D3D12_RENDER_TARGET_VIEW_DESC rtvDesc{};
	rtvDesc.Format = kColorFormat;
	rtvDesc.ViewDimension = D3D12_RTV_DIMENSION_TEXTURE2D;
	device->CreateRenderTargetView(colorResource_.Get(), &rtvDesc, rtvHandle_);

	// DSV
	dsvIndex_ = heapManager->AllocateDSV();
	dsvHandle_ = heapManager->GetDSVHandle(dsvIndex_);
	D3D12_DEPTH_STENCIL_VIEW_DESC dsvDesc{};
	dsvDesc.Format = kDepthFormat;
	dsvDesc.ViewDimension = D3D12_DSV_DIMENSION_TEXTURE2D;
	device->CreateDepthStencilView(depthResource_.Get(), &dsvDesc, dsvHandle_);

	// SRV
	srvSlot_ = srvManager->AllocateSlot();
	srvManager->CreateRenderTextureSRV(srvSlot_->GetIndex(), colorResource_);
	srvHandle_ = srvManager->GetGPUHandle(srvSlot_->GetIndex());

	// ビューポート・シザーは全体
	viewport_ = { 0.0f, 0.0f, float(width_), float(height_), 0.0f, 1.0f };
	scissorRect_ = { 0, 0, LONG(width_), LONG(height_) };
}

uint32_t RenderTexture::GetSRVIndex() const {
	assert(srvSlot_);
	return srvSlot_->GetIndex();
}

void RenderTexture::CreateColorResource(ID3D12Device* device) {
	D3D12_RESOURCE_DESC resourceDesc{};
	resourceDesc.Width = width_;
	resourceDesc.Height = height_;
	resourceDesc.MipLevels = 1;
	resourceDesc.DepthOrArraySize = 1;
	resourceDesc.Format = kColorFormat;
	resourceDesc.SampleDesc.Count = 1;
	resourceDesc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
	resourceDesc.Flags = D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;

	D3D12_HEAP_PROPERTIES heapProperties{};
	heapProperties.Type = D3D12_HEAP_TYPE_DEFAULT;

	D3D12_CLEAR_VALUE clearValue{};
	clearValue.Format = kColorFormat;
	clearValue.Color[0] = clearColor_.x;
	clearValue.Color[1] = clearColor_.y;
	clearValue.Color[2] = clearColor_.z;
	clearValue.Color[3] = clearColor_.w;

	// 描く前に表示されてもよいように、SRVの状態で作る
	colorState_ = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
	HRESULT hr = device->CreateCommittedResource(
		&heapProperties,
		D3D12_HEAP_FLAG_NONE,
		&resourceDesc,
		colorState_,
		&clearValue,
		IID_PPV_ARGS(&colorResource_));
	assert(SUCCEEDED(hr));
}

void RenderTexture::CreateDepthResource(ID3D12Device* device) {
	D3D12_RESOURCE_DESC resourceDesc{};
	resourceDesc.Width = width_;
	resourceDesc.Height = height_;
	resourceDesc.MipLevels = 1;
	resourceDesc.DepthOrArraySize = 1;
	resourceDesc.Format = kDepthFormat;
	resourceDesc.SampleDesc.Count = 1;
	resourceDesc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
	resourceDesc.Flags = D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL;

	D3D12_HEAP_PROPERTIES heapProperties{};
	heapProperties.Type = D3D12_HEAP_TYPE_DEFAULT;

	D3D12_CLEAR_VALUE clearValue{};
	clearValue.Format = kDepthFormat;
	clearValue.DepthStencil.Depth = 1.0f;

	HRESULT hr = device->CreateCommittedResource(
		&heapProperties,
		D3D12_HEAP_FLAG_NONE,
		&resourceDesc,
		D3D12_RESOURCE_STATE_DEPTH_WRITE,
		&clearValue,
		IID_PPV_ARGS(&depthResource_));
	assert(SUCCEEDED(hr));
}

void RenderTexture::Release() {
	if (!colorResource_) { return; }

	if (auto list = releaseList_.lock()) {
		// このフレームの描画で使っている可能性があるので、GPUの完了後に解放する
		list->resources.push_back(colorResource_);
		list->resources.push_back(depthResource_);
		list->rtvIndices.push_back(rtvIndex_);
		list->dsvIndices.push_back(dsvIndex_);
	}
	// DirectXContextが終了済みなら、GPUは待機済みなのでそのまま解放する

	colorResource_.Reset();
	depthResource_.Reset();
	srvSlot_.reset();
	srvHandle_ = {};
}

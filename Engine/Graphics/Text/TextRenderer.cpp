#include "TextRenderer.h"
#include "Engine/Graphics/Core/DirectXContext/DirectXContext.h"
#include "Engine/Graphics/Core/CommandListManager/CommandListManager.h"
#include "Engine/Graphics/GPUResource/SRVManager/SRVManager.h"
#include "Engine/Graphics/GPUResource/BufferManager/BufferManager.h"
#include <Externals/DirectXTex/d3dx12.h>
#include <algorithm>
#include <cassert>
#include <cstring>

bool TextRenderer::Initialize(DirectXContext* dxContext, const std::string& fontPath) {
	device_ = dxContext->GetDeviceManager()->GetDevice().Get();
	commandListManager_ = dxContext->GetCommandListManager();
	srvManager_ = dxContext->GetSRVManager();
	auto bufferManager = dxContext->GetBufferManager();

	if (!cache_.LoadFont(fontPath)) {
		OutputDebugStringA(("[TextRenderer] font load failed: " + fontPath + "\n").c_str());
		return false;
	}

	// アトラス(R8の1枚テクスチャ)
	const UINT size = GlyphCache::kAtlasSize;
	D3D12_RESOURCE_DESC desc{};
	desc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
	desc.Width = size;
	desc.Height = size;
	desc.DepthOrArraySize = 1;
	desc.MipLevels = 1;
	desc.Format = DXGI_FORMAT_R8_UNORM;
	desc.SampleDesc.Count = 1;
	desc.Layout = D3D12_TEXTURE_LAYOUT_UNKNOWN;

	D3D12_HEAP_PROPERTIES heap{};
	heap.Type = D3D12_HEAP_TYPE_DEFAULT;
	HRESULT hr = device_->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &desc,
		D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, nullptr, IID_PPV_ARGS(&atlas_));
	if (FAILED(hr)) { return false; }

	UINT numRows = 0;
	UINT64 rowSize = 0, totalBytes = 0;
	device_->GetCopyableFootprints(&desc, 0, 1, 0, &atlasFootprint_, &numRows, &rowSize, &totalBytes);
	atlasUpload_ = bufferManager->CreateUploadBuffer(static_cast<size_t>(totalBytes));
	atlasUpload_->Map(0, nullptr, reinterpret_cast<void**>(&atlasMapped_));
	std::memset(atlasMapped_, 0, static_cast<size_t>(totalBytes));

	srvIndex_ = srvManager_->Allocate();
	srvManager_->CreateTextureSRV(srvIndex_, atlas_.Get(), DXGI_FORMAT_R8_UNORM, 1, false);

	// 頂点バッファ
	vertexBuffer_ = bufferManager->CreateUploadBuffer(sizeof(Vertex) * 4 * kMaxGlyphsPerFrame);
	vertexBuffer_->Map(0, nullptr, reinterpret_cast<void**>(&vertexMapped_));

	// インデックスバッファ(全ての文字列で共通。各描画のBaseVertexで頂点位置をずらす)
	indexBuffer_ = bufferManager->CreateUploadBuffer(sizeof(uint16_t) * 6 * kMaxGlyphsPerFrame);
	uint16_t* indices = nullptr;
	indexBuffer_->Map(0, nullptr, reinterpret_cast<void**>(&indices));
	for (uint32_t i = 0; i < kMaxGlyphsPerFrame; ++i) {
		const uint16_t base = static_cast<uint16_t>(i * 4);
		// 頂点の並びは 0:左上 1:右上 2:左下 3:右下
		indices[i * 6 + 0] = base + 0;
		indices[i * 6 + 1] = base + 1;
		indices[i * 6 + 2] = base + 2;
		indices[i * 6 + 3] = base + 2;
		indices[i * 6 + 4] = base + 1;
		indices[i * 6 + 5] = base + 3;
	}
	indexBuffer_->Unmap(0, nullptr);

	// 縁取りなどの定数
	paramsBuffer_ = bufferManager->CreateUploadBuffer(size_t(kParamsSize) * kMaxDrawsPerFrame);
	paramsBuffer_->Map(0, nullptr, reinterpret_cast<void**>(&paramsMapped_));

	initialized_ = true;
	return true;
}

void TextRenderer::BeginFrame() {
	vertexCursor_ = 0;
	drawCount_ = 0;
}

void TextRenderer::FlushAtlas() {
	// グリフがなければ(初回の全体転送を除いて)何もしない
	std::vector<GlyphCache::Rect> rects;
	cache_.TakeDirtyRects(rects);
	dirtyRects_.insert(dirtyRects_.end(), rects.begin(), rects.end());
	if (dirtyRects_.empty() && !needFullCopy_) { return; }

	// 1) CPU: 転送元バッファへ書き込む
	const uint8_t* src = cache_.Pixels();
	const size_t pitch = atlasFootprint_.Footprint.RowPitch;
	const int size = GlyphCache::kAtlasSize;
	if (needFullCopy_) {
		for (int y = 0; y < size; ++y) {
			std::memcpy(atlasMapped_ + atlasFootprint_.Offset + y * pitch, src + size_t(y) * size, size);
		}
	} else {
		for (const auto& r : dirtyRects_) {
			for (int y = r.y; y < r.y + r.h; ++y) {
				std::memcpy(atlasMapped_ + atlasFootprint_.Offset + y * pitch + r.x, src + size_t(y) * size + r.x, r.w);
			}
		}
	}

	// 2) GPU: コピーコマンドを積む(前のDrawで使ったアトラスの内容は、コマンドの順序どおりに保たれる)
	auto cmdList = commandListManager_->GetCommandList();
	auto toCopy = CD3DX12_RESOURCE_BARRIER::Transition(atlas_.Get(),
		D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_COPY_DEST);
	cmdList->ResourceBarrier(1, &toCopy);

	CD3DX12_TEXTURE_COPY_LOCATION dst(atlas_.Get(), 0);
	CD3DX12_TEXTURE_COPY_LOCATION srcLoc(atlasUpload_.Get(), atlasFootprint_);
	if (needFullCopy_) {
		cmdList->CopyTextureRegion(&dst, 0, 0, 0, &srcLoc, nullptr);
	} else {
		for (const auto& r : dirtyRects_) {
			// 転送元はテクスチャ全体のフットプリント内の矩形を指定する
			D3D12_BOX box{ UINT(r.x), UINT(r.y), 0, UINT(r.x + r.w), UINT(r.y + r.h), 1 };
			cmdList->CopyTextureRegion(&dst, UINT(r.x), UINT(r.y), 0, &srcLoc, &box);
		}
	}

	auto toRead = CD3DX12_RESOURCE_BARRIER::Transition(atlas_.Get(),
		D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
	cmdList->ResourceBarrier(1, &toRead);

	dirtyRects_.clear();
	needFullCopy_ = false;
}

bool TextRenderer::Build(const std::string& utf8, const Vector2& pos, const TextStyle& style, TextBatch& out) {
	if (!initialized_ || utf8.empty() || style.size <= 0.0f) { return false; }
	if (drawCount_ >= kMaxDrawsPerFrame) { return false; }

	TextLayoutOptions options;
	options.size = style.size;
	options.maxWidth = style.maxWidth;
	options.lineSpacing = style.lineSpacing;

	placed_.clear();
	cache_.Layout(utf8, options, &placed_, nullptr, nullptr);
	if (placed_.empty()) { return false; }

	// 1フレームの上限を超える分は描かない
	const uint32_t remaining = kMaxGlyphsPerFrame - vertexCursor_ / 4;
	const uint32_t count = std::min<uint32_t>(uint32_t(placed_.size()), remaining);
	if (count == 0) { return false; }

	// 新しい文字があればアトラスを更新(このDrawより前にコピーが実行されるよう、ここで積む)
	FlushAtlas();

	// 頂点データ
	Vertex* v = vertexMapped_ + vertexCursor_;
	const float cr = style.color.x, cg = style.color.y, cb = style.color.z, ca = style.color.w;
	for (uint32_t i = 0; i < count; ++i) {
		const PlacedGlyph& p = placed_[i];
		const float x0 = pos.x + p.x0, y0 = pos.y + p.y0, x1 = pos.x + p.x1, y1 = pos.y + p.y1;
		const float xs[4] = { x0, x1, x0, x1 };
		const float ys[4] = { y0, y0, y1, y1 };
		const float us[4] = { p.u0, p.u1, p.u0, p.u1 };
		const float vs[4] = { p.v0, p.v0, p.v1, p.v1 };
		for (int k = 0; k < 4; ++k) {
			Vertex& vt = v[i * 4 + k];
			vt.position[0] = xs[k]; vt.position[1] = ys[k]; vt.position[2] = 0.0f; vt.position[3] = 1.0f;
			vt.texcoord[0] = us[k]; vt.texcoord[1] = vs[k];
			vt.normal[0] = 0.0f; vt.normal[1] = 0.0f; vt.normal[2] = -1.0f;
			vt.color[0] = cr; vt.color[1] = cg; vt.color[2] = cb; vt.color[3] = ca;
		}
	}

	// 縁取りの太さ: 表示のpx → 基準サイズでのpx → SDFの値(0〜1)
	// 余白(kPadding)を超える分は描けないので、少し手前で止める
	float outline = 0.0f;
	if (style.outlineWidth > 0.0f) {
		const float basePx = style.outlineWidth * GlyphCache::kBaseSize / style.size;
		outline = min(basePx * GlyphCache::kPixelDistScale / 255.0f, 0.45f);
	}
	Params params{};
	params.outlineColor = style.outlineColor;
	params.outlineWidth = outline;
	std::memcpy(paramsMapped_ + size_t(drawCount_) * kParamsSize, &params, sizeof(params));

	// 出力
	const UINT vertexStride = sizeof(Vertex);
	out.vbv.BufferLocation = vertexBuffer_->GetGPUVirtualAddress() + size_t(vertexCursor_) * vertexStride;
	out.vbv.SizeInBytes = count * 4 * vertexStride;
	out.vbv.StrideInBytes = vertexStride;
	out.ibv.BufferLocation = indexBuffer_->GetGPUVirtualAddress();
	out.ibv.SizeInBytes = count * 6 * sizeof(uint16_t);
	out.ibv.Format = DXGI_FORMAT_R16_UINT;
	out.indexCount = count * 6;
	out.baseVertex = 0; // VBVの先頭を描画ごとにずらしているので0でよい
	out.paramsCBV = paramsBuffer_->GetGPUVirtualAddress() + size_t(drawCount_) * kParamsSize;
	out.atlasSRV = srvManager_->GetGPUHandle(srvIndex_);

	vertexCursor_ += count * 4;
	++drawCount_;
	return true;
}

Vector2 TextRenderer::Measure(const std::string& utf8, const TextStyle& style) {
	if (!initialized_) { return { 0.0f,0.0f }; }
	TextLayoutOptions options;
	options.size = style.size;
	options.maxWidth = style.maxWidth;
	options.lineSpacing = style.lineSpacing;
	float w = 0.0f, h = 0.0f;
	cache_.Layout(utf8, options, nullptr, &w, &h);
	return { w,h };
}

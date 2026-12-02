#pragma once
#include "Engine/Graphics/Text/GlyphCache.h"
#include "Engine/Math/Vector2/Vector2.h"
#include "Engine/Math/Vector4/Vector4.h"

#include <d3d12.h>
#include <wrl.h>
#include <cstdint>
#include <string>
#include <vector>

class DirectXContext;
class CommandListManager;
class SRVManager;

/// <summary>
/// 文字列の描画設定
/// </summary>
struct TextStyle {
	float size = 24.0f;							// 文字サイズ(px)
	Vector4 color = { 1.0f,1.0f,1.0f,1.0f };	// 文字の色
	float outlineWidth = 0.0f;					// 縁取りの太さ(px)。0なら縁取りなし
	Vector4 outlineColor = { 0.0f,0.0f,0.0f,1.0f };	// 縁取りの色
	float maxWidth = 0.0f;						// 折り返す幅(px)。0なら折り返さない
	float lineSpacing = 1.0f;					// 行間の倍率
};

/// <summary>
/// 1回の文字列描画に必要なGPU側のデータ
/// </summary>
struct TextBatch {
	D3D12_VERTEX_BUFFER_VIEW vbv{};
	D3D12_INDEX_BUFFER_VIEW ibv{};
	uint32_t indexCount = 0;
	INT baseVertex = 0;
	D3D12_GPU_VIRTUAL_ADDRESS paramsCBV = 0;	// 縁取りの設定(b0)
	D3D12_GPU_DESCRIPTOR_HANDLE atlasSRV{};
};

/// <summary>
/// 文字列描画。アトラスの転送と頂点データの作成までを行い、実際のドローコールはRendererが発行する
/// </summary>
class TextRenderer {
public:
	// 1フレームに描ける最大数
	static constexpr uint32_t kMaxGlyphsPerFrame = 8192;
	static constexpr uint32_t kMaxDrawsPerFrame = 1024;

	/// <summary>
	/// 初期化(フォントが読めなくても続行するが、文字は描画されない)
	/// </summary>
	bool Initialize(DirectXContext* dxContext, const std::string& fontPath);

	// フレーム開始時に呼ぶ(前フレームのGPU処理が終わっていること)
	void BeginFrame();

	/// <summary>
	/// 描画データを作る(必要ならアトラスの更新コマンドも積む)
	/// </summary>
	/// <param name="pos">文字列の左上(px)</param>
	/// <returns>描くものがなければfalse</returns>
	bool Build(const std::string& utf8, const Vector2& pos, const TextStyle& style, TextBatch& out);

	// 文字列の大きさ(px)
	Vector2 Measure(const std::string& utf8, const TextStyle& style);

private:
	struct Vertex {
		float position[4];
		float texcoord[2];
		float normal[3];
		float color[4];
	};
	struct Params {
		Vector4 outlineColor;
		float outlineWidth;	// SDFの値(0〜1)に換算したもの
		float padding[3];
	};
	static constexpr UINT kParamsSize = (sizeof(Params) + 255) & ~255;

	// 新しく作られたグリフをGPUのアトラスへ転送する
	void FlushAtlas();

	GlyphCache cache_;
	bool initialized_ = false;

	ID3D12Device* device_ = nullptr;
	CommandListManager* commandListManager_ = nullptr;
	SRVManager* srvManager_ = nullptr;

	// アトラス
	Microsoft::WRL::ComPtr<ID3D12Resource> atlas_;
	Microsoft::WRL::ComPtr<ID3D12Resource> atlasUpload_;
	uint8_t* atlasMapped_ = nullptr;
	D3D12_PLACED_SUBRESOURCE_FOOTPRINT atlasFootprint_{};
	uint32_t srvIndex_ = UINT32_MAX;
	bool needFullCopy_ = true;	// 初回は全体を転送(ゴミが残らないようにするため)
	std::vector<GlyphCache::Rect> dirtyRects_;

	// 頂点・インデックス・定数(いずれもUploadヒープ。毎フレーム先頭から使い直す)
	Microsoft::WRL::ComPtr<ID3D12Resource> vertexBuffer_;
	Vertex* vertexMapped_ = nullptr;
	Microsoft::WRL::ComPtr<ID3D12Resource> indexBuffer_;
	Microsoft::WRL::ComPtr<ID3D12Resource> paramsBuffer_;
	uint8_t* paramsMapped_ = nullptr;

	uint32_t vertexCursor_ = 0;
	uint32_t drawCount_ = 0;

	std::vector<PlacedGlyph> placed_;	// Build内の作業用
};

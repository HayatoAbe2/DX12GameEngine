#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

// 文字列レイアウトの設定
struct TextLayoutOptions {
	float size = 24.0f;			// 文字サイズ(px)
	float maxWidth = 0.0f;		// 折り返す幅(px)。0なら折り返さない(\nでの改行は常に有効)
	float lineSpacing = 1.0f;	// 行間の倍率
};

// レイアウト済みの1文字(座標は文字列の左上を原点とした表示サイズのpx)
struct PlacedGlyph {
	float x0, y0, x1, y1;	// 四角形
	float u0, v0, u1, v1;	// アトラス上のUV
};

/// <summary>
/// TrueTypeフォントからSDFのグリフを生成し、1枚のアトラス(CPU側)に詰めるクラス。
/// 描画APIには依存しない。必要になった文字だけを生成してキャッシュする。
/// </summary>
class GlyphCache {
public:
	// アトラスの一辺(px)。R8の1枚テクスチャ
	static constexpr int kAtlasSize = 2048;
	// SDF生成の基準サイズ(px)。表示サイズはこの四角形を拡大縮小して作る
	static constexpr float kBaseSize = 48.0f;
	// SDFの余白(基準サイズでのpx)。縁取りの最大の太さになる
	static constexpr int kPadding = 6;
	// SDFの値が基準サイズの1pxあたりに変化する量(0〜255)
	static constexpr float kPixelDistScale = 128.0f / kPadding;

	struct Rect { int x, y, w, h; };

	GlyphCache();
	~GlyphCache();

	// フォント(.ttf/.otf/.ttc)を読み込む。読み込み済みのグリフは破棄する
	bool LoadFont(const std::string& path);
	bool IsLoaded() const { return loaded_; }

	// 文字列をレイアウトする。outがnullptrなら大きさの計測のみ
	// outSize: 文字列全体の大きさ(px)
	void Layout(const std::string& utf8, const TextLayoutOptions& options, std::vector<PlacedGlyph>* out, float* outWidth, float* outHeight);

	// CPU側のアトラス(R8、kAtlasSize x kAtlasSize、行ピッチ=kAtlasSize)
	const uint8_t* Pixels() const { return atlas_.data(); }

	// 前回の取得以降に書き込まれた矩形を取り出す。何もなければfalse
	bool TakeDirtyRects(std::vector<Rect>& out);

	// アトラスが埋まって描けなかった文字があるか
	bool IsFull() const { return full_; }

	// UTF-8の1文字を読み進める(不正なバイト列は U+FFFD)
	static uint32_t DecodeUtf8(const std::string& s, size_t& index);

private:
	struct Glyph {
		float u0 = 0, v0 = 0, u1 = 0, v1 = 0;
		float xoff = 0, yoff = 0;	// 基準サイズでの、ペン位置(ベースライン)から四角形左上へのオフセット
		float w = 0, h = 0;			// 基準サイズでの四角形の大きさ
		float advance = 0;			// 基準サイズでの送り幅
		bool visible = false;
	};

	const Glyph& GetGlyph(uint32_t codepoint);

	bool loaded_ = false;
	bool full_ = false;
	std::vector<uint8_t> fontData_;
	// stbtt_fontinfoの実体はcpp側に隠す
	struct FontImpl;
	std::unique_ptr<FontImpl> font_;
	float baseScale_ = 0.0f;
	float ascent_ = 0.0f;		// 基準サイズでのpx
	float lineHeight_ = 0.0f;	// 基準サイズでのpx

	std::unordered_map<uint32_t, Glyph> glyphs_;
	std::vector<uint8_t> atlas_;
	std::vector<Rect> dirty_;

	// 詰め込み(左から右へ、行が埋まったら次の行)
	int cursorX_ = 0;
	int cursorY_ = 0;
	int rowHeight_ = 0;
};

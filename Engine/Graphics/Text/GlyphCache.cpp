#include "GlyphCache.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <fstream>

// stb_truetype(imguiに同梱のもの)をこのファイル内だけで実装する
#ifdef _MSC_VER
#pragma warning(push, 0)
#endif
#define STBTT_STATIC
#define STB_TRUETYPE_IMPLEMENTATION
#include "imstb_truetype.h"
#ifdef _MSC_VER
#pragma warning(pop)
#endif

struct GlyphCache::FontImpl {
	stbtt_fontinfo info{};
};

GlyphCache::GlyphCache() = default;
GlyphCache::~GlyphCache() = default;

bool GlyphCache::LoadFont(const std::string& path) {
	loaded_ = false;
	full_ = false;
	glyphs_.clear();
	dirty_.clear();
	atlas_.assign(size_t(kAtlasSize) * kAtlasSize, 0);
	cursorX_ = cursorY_ = rowHeight_ = 0;

	std::ifstream file(path, std::ios::binary);
	if (!file) { return false; }
	fontData_.assign(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
	if (fontData_.empty()) { return false; }

	font_ = std::make_unique<FontImpl>();
	// .ttcなら先頭のフォントを使う(.ttf/.otfなら0が返る)
	int offset = stbtt_GetFontOffsetForIndex(fontData_.data(), 0);
	if (offset < 0 || !stbtt_InitFont(&font_->info, fontData_.data(), offset)) { return false; }

	baseScale_ = stbtt_ScaleForPixelHeight(&font_->info, kBaseSize);
	int ascent, descent, lineGap;
	stbtt_GetFontVMetrics(&font_->info, &ascent, &descent, &lineGap);
	ascent_ = ascent * baseScale_;
	lineHeight_ = (ascent - descent + lineGap) * baseScale_;

	loaded_ = true;
	return true;
}

uint32_t GlyphCache::DecodeUtf8(const std::string& s, size_t& i) {
	const auto byte = [&](size_t k) { return static_cast<uint8_t>(s[k]); };
	uint32_t c = byte(i);
	int extra = 0;
	if (c < 0x80) { ++i; return c; }
	else if ((c & 0xE0) == 0xC0) { c &= 0x1F; extra = 1; }
	else if ((c & 0xF0) == 0xE0) { c &= 0x0F; extra = 2; }
	else if ((c & 0xF8) == 0xF0) { c &= 0x07; extra = 3; }
	else { ++i; return 0xFFFD; }

	if (i + extra >= s.size()) { i = s.size(); return 0xFFFD; }
	for (int k = 1; k <= extra; ++k) {
		uint8_t b = byte(i + k);
		if ((b & 0xC0) != 0x80) { i += k; return 0xFFFD; }
		c = (c << 6) | (b & 0x3F);
	}
	i += extra + 1;
	return c;
}

const GlyphCache::Glyph& GlyphCache::GetGlyph(uint32_t cp) {
	auto it = glyphs_.find(cp);
	if (it != glyphs_.end()) { return it->second; }

	Glyph g;
	int advance = 0, lsb = 0;
	stbtt_GetCodepointHMetrics(&font_->info, int(cp), &advance, &lsb);
	g.advance = advance * baseScale_;

	int w = 0, h = 0, xoff = 0, yoff = 0;
	unsigned char* sdf = stbtt_GetCodepointSDF(&font_->info, baseScale_, int(cp),
		kPadding, 128, kPixelDistScale, &w, &h, &xoff, &yoff);

	// 空白などの輪郭を持たない文字はnullptrが返る(送り幅だけ進める)
	if (sdf && w > 0 && h > 0) {
		// 行に入りきらなければ次の行へ
		if (cursorX_ + w > kAtlasSize) {
			cursorX_ = 0;
			cursorY_ += rowHeight_ + 1;
			rowHeight_ = 0;
		}
		if (cursorY_ + h > kAtlasSize) {
			full_ = true; // 描けない文字は空白扱い
		} else {
			for (int y = 0; y < h; ++y) {
				std::memcpy(&atlas_[size_t(cursorY_ + y) * kAtlasSize + cursorX_], sdf + size_t(y) * w, size_t(w));
			}
			g.u0 = float(cursorX_) / kAtlasSize;
			g.v0 = float(cursorY_) / kAtlasSize;
			g.u1 = float(cursorX_ + w) / kAtlasSize;
			g.v1 = float(cursorY_ + h) / kAtlasSize;
			g.xoff = float(xoff);
			g.yoff = float(yoff);
			g.w = float(w);
			g.h = float(h);
			g.visible = true;
			dirty_.push_back({ cursorX_, cursorY_, w, h });

			cursorX_ += w + 1;
			rowHeight_ = std::max(rowHeight_, h);
		}
	}
	if (sdf) { stbtt_FreeSDF(sdf, nullptr); }

	return glyphs_.emplace(cp, g).first->second;
}

void GlyphCache::Layout(const std::string& utf8, const TextLayoutOptions& options,
	std::vector<PlacedGlyph>* out, float* outWidth, float* outHeight) {
	if (outWidth) { *outWidth = 0.0f; }
	if (outHeight) { *outHeight = 0.0f; }
	if (!loaded_ || utf8.empty()) { return; }

	const float s = options.size / kBaseSize;
	const float lineAdvance = lineHeight_ * s * options.lineSpacing;

	float penX = 0.0f;
	float baseline = ascent_ * s;
	float maxWidth = 0.0f;
	int lines = 1;

	size_t i = 0;
	while (i < utf8.size()) {
		uint32_t cp = DecodeUtf8(utf8, i);
		if (cp == '\r') { continue; }
		if (cp == '\n') {
			maxWidth = std::max(maxWidth, penX);
			penX = 0.0f;
			baseline += lineAdvance;
			++lines;
			continue;
		}

		const Glyph& g = GetGlyph(cp);
		const float adv = g.advance * s;

		// 折り返し(行頭の1文字目は幅を超えても置く)
		if (options.maxWidth > 0.0f && penX > 0.0f && penX + adv > options.maxWidth) {
			maxWidth = std::max(maxWidth, penX);
			penX = 0.0f;
			baseline += lineAdvance;
			++lines;
		}

		if (out && g.visible) {
			PlacedGlyph p;
			p.x0 = penX + g.xoff * s;
			p.y0 = baseline + g.yoff * s;
			p.x1 = p.x0 + g.w * s;
			p.y1 = p.y0 + g.h * s;
			p.u0 = g.u0; p.v0 = g.v0; p.u1 = g.u1; p.v1 = g.v1;
			out->push_back(p);
		}
		penX += adv;
	}
	maxWidth = std::max(maxWidth, penX);

	if (outWidth) { *outWidth = maxWidth; }
	if (outHeight) { *outHeight = lineAdvance * lines; }
}

bool GlyphCache::TakeDirtyRects(std::vector<Rect>& out) {
	out.clear();
	if (dirty_.empty()) { return false; }
	out.swap(dirty_);
	return true;
}

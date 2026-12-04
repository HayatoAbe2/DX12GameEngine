#pragma once
#include <algorithm>
#include <cstdint>
#include "Engine/Math/Vector2/Vector2.h"

/// <summary>
/// ウィンドウ(描画)の大きさと、UIの座標
/// UIは常に kSize(1280x720)の仮想画面の座標で配置し、実際のウィンドウの大きさに合わせて
/// 縦横比を保ったまま拡大・縮小して描く(ウィンドウの縦横比が違うときは中央に寄せる)
/// </summary>
namespace WindowConfig {
	// 起動時のクライアント領域の大きさ(UIの仮想画面の大きさでもある)
	inline constexpr int32_t kWidth = 1280;
	inline constexpr int32_t kHeight = 720;

	// ウィンドウを小さくできる限界(クライアント領域)
	inline constexpr int32_t kMinWidth = 640;
	inline constexpr int32_t kMinHeight = 360;

	// UIの配置用(float)
	inline constexpr Vector2 kSize = { float(kWidth), float(kHeight) };
	inline constexpr Vector2 kCenter = { kSize.x * 0.5f, kSize.y * 0.5f };
	// 縦横比(横 / 縦)。ウィンドウの大きさを変えるときもこの比に保つ
	inline constexpr float kAspect = kSize.x / kSize.y;

	// UI座標での矩形(左上・大きさ)
	struct UIRect {
		Vector2 origin;
		Vector2 size;
	};

	/// <summary>
	/// 実際のクライアント領域(ピクセル)全体が、UI座標でどの範囲になるか
	/// 縦横比が同じなら {0,0}-kSize。違うときは、はみ出した方向に広がる(左上がマイナスになる)
	/// </summary>
	inline UIRect VisibleUIRect(const Vector2& clientSize) {
		if (clientSize.x <= 0.0f || clientSize.y <= 0.0f) { return { { 0.0f, 0.0f }, kSize }; }
		// UI座標1あたりのピクセル数(縦横で小さい方に合わせ、kSize が必ず全部入るようにする)
		const float scale = (std::min)(clientSize.x / kSize.x, clientSize.y / kSize.y);
		const Vector2 size = { clientSize.x / scale, clientSize.y / scale };
		const Vector2 origin = { (kSize.x - size.x) * 0.5f, (kSize.y - size.y) * 0.5f };
		return { origin, size };
	}

	// クライアント領域のピクセル座標 → UI座標(マウスの位置など)
	inline Vector2 PixelToUI(const Vector2& pixel, const Vector2& clientSize) {
		if (clientSize.x <= 0.0f || clientSize.y <= 0.0f) { return pixel; }
		const UIRect rect = VisibleUIRect(clientSize);
		return {
			rect.origin.x + pixel.x * rect.size.x / clientSize.x,
			rect.origin.y + pixel.y * rect.size.y / clientSize.y };
	}

	// 正規化デバイス座標(-1~1, 上が+) → UI座標(3Dの位置に合わせてUIを出すとき)
	inline Vector2 NdcToUI(const Vector2& ndc, const Vector2& clientSize) {
		const UIRect rect = VisibleUIRect(clientSize);
		return {
			rect.origin.x + (ndc.x + 1.0f) * 0.5f * rect.size.x,
			rect.origin.y + (1.0f - ndc.y) * 0.5f * rect.size.y };
	}
}

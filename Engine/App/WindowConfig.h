#pragma once
#include <cstdint>
#include "Engine/Math/Vector2/Vector2.h"

/// <summary>
/// ウィンドウ(描画)の大きさ
/// ウィンドウの生成と、UIの配置(1280x720を基準にしている)で共通に使う
/// </summary>
namespace WindowConfig {
	inline constexpr int32_t kWidth = 1280;
	inline constexpr int32_t kHeight = 720;

	// UIの配置用(float)
	inline constexpr Vector2 kSize = { float(kWidth), float(kHeight) };
	inline constexpr Vector2 kCenter = { kSize.x * 0.5f, kSize.y * 0.5f };
}

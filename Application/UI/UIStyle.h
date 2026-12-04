#pragma once
#include "Engine/Math/Vector4/Vector4.h"

/// <summary>
/// UIの文字で共通に使う見た目
/// </summary>
namespace UIStyle {
	inline constexpr float kTextOutlineWidth = 3.0f;					// 文字の縁取りの太さ
	inline constexpr Vector4 kLabelColor = { 0.85f, 0.85f, 0.85f, 1.0f };	// 「HP」「部屋」などの見出し
	inline constexpr Vector4 kValueColor = { 1.0f, 1.0f, 1.0f, 1.0f };		// 数値
	inline constexpr float kLabelValueGap = 8.0f;						// 見出しと数値の間
}

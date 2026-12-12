#pragma once
#include "GameCommon.h"

/// <summary>
/// 操作アイコン(KeyboardAndMouse.dds / XboxController.png)の、画像内のマス
/// どちらの画像も 64x64 のマスが並んでいる。マスは (列, 行) で指定する
/// </summary>
namespace ControlIcons {

	inline constexpr const char* kKeyboardTexture = "Resources/Images/Control/KeyboardAndMouse.dds";
	inline constexpr const char* kPadTexture = "Resources/Images/Control/XboxController.png";

	inline constexpr int kCellSize = 64; // 1マスの大きさ(画像のピクセル)

	struct Cell {
		int column;
		int row;
	};

	// スプライトに、画像の指定したマスを表示させる
	inline void SetCell(Sprite* sprite, const Cell& cell) {
		sprite->SetTextureRect(
			float(kCellSize * cell.column), float(kCellSize * cell.row),
			float(kCellSize), float(kCellSize));
	}

	// ---- キーボード・マウス(Pressed は押している間の絵) ----
	inline constexpr Cell kKeyF = { 1, 9 };				// 拾う
	inline constexpr Cell kKeyFPressed = { 0, 9 };
	inline constexpr Cell kKeySpace = { 16, 4 };		// 回避
	inline constexpr Cell kMouseLeft = { 14, 2 };		// 撃つ
	inline constexpr Cell kKeyTab = { 5, 3 };			// 武器の入れ替え
	inline constexpr Cell kKeyW = { 2, 2 };				// 移動
	inline constexpr Cell kKeyA = { 4, 14 };
	inline constexpr Cell kKeyS = { 2, 4 };
	inline constexpr Cell kKeyD = { 1, 10 };

	// ---- コントローラー ----
	inline constexpr Cell kPadLeftStick = { 7, 0 };		// 移動
	inline constexpr Cell kPadA = { 2, 8 };				// 拾う
	inline constexpr Cell kPadAPressed = { 3, 8 };
	inline constexpr Cell kPadLT = { 2, 2 };			// 回避
	inline constexpr Cell kPadLTPressed = { 1, 2 };
	inline constexpr Cell kPadRT = { 8, 2 };			// 撃つ
	inline constexpr Cell kPadRTPressed = { 7, 2 };
	inline constexpr Cell kPadRB = { 4, 2 };			// 武器の入れ替え
	inline constexpr Cell kPadRBPressed = { 3, 2 };
	inline constexpr Cell kPadDpadLeftRight = { 8, 6 };	// パッシブの説明を見る(十字キー左右)
	inline constexpr Cell kPadDpadLeft = { 0, 5 };		// 左を押している
	inline constexpr Cell kPadDpadRight = { 3, 5 };		// 右を押している
}

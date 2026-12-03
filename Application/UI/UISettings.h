#pragma once

/// <summary>
/// UIの表示設定(動画撮影用にUIを消す)
/// F1 で 通常 → UIなし → UI・足元表示なし → 通常 … と切り替わる
/// </summary>
namespace UISettings {

	enum class Mode {
		Normal,		// 通常
		HideUI,		// HUD・ダメージ表示・アイテム説明・値段・操作表示を消す
		HideAll,	// さらに足元の円(当たり判定・ターゲット)も消す
		Count
	};

	inline Mode& CurrentMode() {
		static Mode mode = Mode::Normal;
		return mode;
	}

	// UI(画面上の表示)を出すか
	inline bool ShowUI() { return CurrentMode() == Mode::Normal; }
	// 足元の円(当たり判定・ターゲットの印)を出すか
	inline bool ShowMarkers() { return CurrentMode() != Mode::HideAll; }

	// 次のモードへ
	inline void Cycle() {
		CurrentMode() = Mode((int(CurrentMode()) + 1) % int(Mode::Count));
	}

	inline const char* ModeName(Mode mode) {
		switch (mode) {
		case Mode::HideUI:  return "UIなし";
		case Mode::HideAll: return "UI・足元表示なし";
		default:            return "通常";
		}
	}
}

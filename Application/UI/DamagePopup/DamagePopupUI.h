#pragma once
#include "GameCommon.h"
#include <string>
#include <vector>

/// <summary>
/// ダメージ数値の表示(当たった位置から飛び上がって消える)
/// 与えたダメージは白、受けたダメージは赤、炎上のダメージは橙
/// どこからでも Spawn で出せる。更新と描画は UIDrawer が行う
/// </summary>
class DamagePopupUI {
public:
	enum class Kind {
		Dealt,	// 与えた(白)
		Taken,	// 受けた(赤)
		Burn,	// 炎上で与えた(橙)
	};

	// ダメージ表示を出す(worldPos: 当たったキャラクターの位置)
	static void Spawn(const Vector3& worldPos, float damage, Kind kind);
	// すべて消す(シーン開始時など)
	static void Clear();

	static void Update();
	static void Draw();

private:
	struct Popup {
		Vector3 worldPos{};
		std::string text;
		Kind kind = Kind::Dealt;
		float timer = 0.0f;		// 出てからの経過時間(秒)
		float driftX = 0.0f;	// 横に流れる速さ(px/秒)
	};
	static std::vector<Popup>& Popups();
	// 数値の文字列(整数なら小数点なし)
	static std::string FormatDamage(float damage);

	// ---- 見た目 ----
	static constexpr float kLifeTime = 0.8f;		// 表示時間(秒)
	static constexpr float kFadeTime = 0.25f;		// 最後に消えていく時間(秒)
	static constexpr float kJumpSpeed = 420.0f;		// 飛び上がる初速(px/秒)
	static constexpr float kGravity = 1000.0f;		// 落ちる加速度(px/秒^2)
	static constexpr float kMaxDrift = 60.0f;		// 横に流れる速さの最大(px/秒)
	static constexpr float kPopTime = 0.12f;		// 出た瞬間に大きく見せる時間(秒)
	static constexpr float kPopScale = 0.6f;		// 出た瞬間の大きさの増加分
	static constexpr float kHeightOffset = 1.2f;	// キャラクターの位置からどれだけ上に出すか(ワールド)
	static constexpr float kDealtFontSize = 28.0f;
	static constexpr float kTakenFontSize = 34.0f;
	static constexpr Vector4 kDealtColor = { 1.0f, 1.0f, 1.0f, 1.0f };
	static constexpr Vector4 kTakenColor = { 1.0f, 0.2f, 0.2f, 1.0f };
	static constexpr Vector4 kBurnColor = { 1.0f, 0.55f, 0.15f, 1.0f };
	static constexpr size_t kMaxPopups = 64;		// 同時に出せる最大数
};

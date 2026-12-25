#pragma once
#include <string>

// 状態異常を受ける側の種類(発動に必要な量が変わる)
enum class StatusTarget {
	Player,			// プレイヤー
	NormalEnemy,	// 通常の敵
	EliteEnemy,		// 強敵の部屋の敵
	BossEnemy,		// ボスの部屋の敵
};

/// <summary>
/// 蓄積型の状態異常に共通の調整値
/// 当たるたびに溜まり、発動に必要な量に届くと発動する。しばらく溜まらないと減っていく
/// 状態異常ごとの調整値(BurnTuning など)が1つ持ち、固有の値だけを足す
/// </summary>
struct StackTuning {
	// 発動に必要な量
	float thresholdPlayer = 100.0f;	// プレイヤー
	float thresholdNormal = 100.0f;	// 通常の敵
	float thresholdElite = 200.0f;	// 強敵の部屋の敵
	float thresholdBoss = 400.0f;	// ボスの部屋の敵

	float decayDelay = 2.0f;	// 最後に溜まってから、減り始めるまでの時間(秒)
	float decaySpeed = 25.0f;	// 減る速さ(1秒あたり)
	float duration = 4.0f;		// 発動している時間(秒)

	float GetThreshold(StatusTarget target) const;
	// 調整値として登録する(thresholdDragSpeed: ImGui で必要な量を動かすときの速さ)
	void Bind(const std::string& group, float thresholdDragSpeed);
};

#pragma once
#include "Objects/Character/Status/StackTuning.h"

/// <summary>
/// 炎上の調整値(グループ "Status/Burn")。プレイヤーにも敵にも使う
/// </summary>
struct BurnTuning {
	StackTuning stack = {
		.thresholdPlayer = 100.0f,
		.thresholdNormal = 100.0f,
		.thresholdElite = 200.0f,
		.thresholdBoss = 400.0f,
		.decayDelay = 2.0f,
		.decaySpeed = 25.0f,
		.duration = 4.0f,
	};
	float interval = 0.5f;	// 燃えるダメージの間隔(秒)
	float damage = 2.0f;	// 燃えるダメージ(1回)

	static BurnTuning& Get();
};

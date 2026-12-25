#pragma once
#include "Objects/Character/Status/StackTuning.h"

/// <summary>
/// 凍結の調整値(グループ "Status/Freeze")。プレイヤーにも敵にも使う
/// 発動に必要な量は、スタック数で数える
/// </summary>
struct FreezeTuning {
	StackTuning stack = {
		.thresholdPlayer = 5.0f,
		.thresholdNormal = 5.0f,
		.thresholdElite = 10.0f,
		.thresholdBoss = 20.0f,
		.decayDelay = 2.0f,
		.decaySpeed = 1.0f,
		.duration = 2.0f,
	};
	float minSpeedRate = 0.4f;	// 凍る直前の移動の速さの倍率(スタックが溜まるほどこの値に近づく)

	static FreezeTuning& Get();
};

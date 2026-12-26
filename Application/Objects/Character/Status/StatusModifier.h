#pragma once
#include "Objects/Character/Status/Burn/BurnStatus.h"

/// <summary>
/// 状態異常への、攻撃した側の補正
/// </summary>
struct StatusModifier {
	BurnModifier burn;
	float freezeChance = 0.0f;	// 当たったときに、通常の敵が凍るスタック数をまるごと溜める確率(0~1)

	// 確率を重ねる(どちらか一方でも当たれば発動する、として合わせる)
	void AddFreezeChance(float chance) { freezeChance = 1.0f - (1.0f - freezeChance) * (1.0f - chance); }
};

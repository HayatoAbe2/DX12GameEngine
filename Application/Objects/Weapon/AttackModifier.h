#pragma once
#include "Objects/Character/Status/StatusModifier.h"
#include "Objects/Weapon/ShotModifier.h"

/// <summary>
/// 攻撃する側(プレイヤー)の補正をまとめたもの。持っているパッシブが順に書き足す
/// </summary>
struct AttackModifier {
	ShotModifier shot;					// 撃つ攻撃
	StatusModifier status;				// 状態異常
	float statusDamageRate = 1.0f;		// 状態異常(種類を問わない)の相手へのダメージの倍率
	float burningDamageRate = 1.0f;		// 燃えている相手へのダメージの倍率
	float frozenDamageRate = 1.0f;		// 凍っている相手へのダメージの倍率

	// 当てる相手の状態に合わせたダメージの倍率
	float GetDamageRate(bool isBurning, bool isFrozen) const {
		const float statusRate = (isBurning || isFrozen) ? statusDamageRate : 1.0f;
		return statusRate * (isBurning ? burningDamageRate : 1.0f) * (isFrozen ? frozenDamageRate : 1.0f);
	}
};

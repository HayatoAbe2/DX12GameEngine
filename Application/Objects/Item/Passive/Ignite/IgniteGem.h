#pragma once
#include "Objects/Item/Passive/Passive.h"

/// <summary>
/// 炎の宝石: 攻撃が当たると、確率で通常の敵がちょうど燃える量の炎上を溜める
/// (強い敵は発動に必要な量が多いので、ゲージが進むだけになる)
/// </summary>
class IgniteGem final : public Passive {
public:
	IgniteGem(std::unique_ptr<Sprite> sprite, std::string description, PassiveContext ctx);
	void ModifyBurn(BurnModifier& modifier) const override;
};

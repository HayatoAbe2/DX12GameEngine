#include "ReloadBoost.h"

ReloadBoost::ReloadBoost(std::unique_ptr<Sprite> sprite, std::string description, PassiveContext ctx) : Passive(std::move(sprite), std::move(description), ctx) {
}

void ReloadBoost::OnUpdate(Weapon* weapon, Weapon* subWeapon) {
	if (subWeapon) {
		subWeapon->GetModifier()[int(ModifierStats::coolTime)].multiply *= 0.5f;
	}
}

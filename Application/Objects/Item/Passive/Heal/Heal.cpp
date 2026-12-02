#include "Heal.h"

Heal::Heal(std::unique_ptr<Sprite> sprite, std::string description, PassiveContext ctx) : Passive(std::move(sprite), std::move(description), ctx) {
}

void Heal::OnEliminate(const Vector2& enemyPos, Character* self) {
	self->Heal(kHealAmount);
}
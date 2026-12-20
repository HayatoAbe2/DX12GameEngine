#include "IgniteGem.h"
#include "Tuning/CharacterTuning.h"

IgniteGem::IgniteGem(std::unique_ptr<Sprite> sprite, std::string description, PassiveContext ctx) : Passive(std::move(sprite), std::move(description), ctx) {
}

void IgniteGem::ModifyBurn(BurnModifier& modifier) const {
	// 2つ持っていれば、確率は重ねて上がる
	modifier.AddIgniteChance(StatusTuning::Get().igniteGemChance);
}

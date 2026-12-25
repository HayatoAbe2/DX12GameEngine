#pragma once
#include "Objects/Character/Reaction/CharacterReaction.h"
#include "Objects/Character/CharacterTuning.h"

/// <summary>
/// 落下中
/// </summary>
class CharacterFall : public CharacterReaction {
public:
	// 落下の速さ・時間は CharacterTuning(調整値)
	CharacterFall() { timer_.Start(CharacterTuning::Get().fallTime); }
	bool Update(Character* self) override;
	CharacterReactionState GetCurrentState() const override { return CharacterReactionState::Fall; }
};

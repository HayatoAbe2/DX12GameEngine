#pragma once
#include "Objects/Character/Reaction/CharacterReaction.h"

/// <summary>
/// 行動不能
/// </summary>
class CharacterStun : public CharacterReaction {
public:
	CharacterStun(float time, const Vector2& velocity) : time_(time),velocity_(velocity) { timer_.Start(time); }
	bool Update(Character* self) override;
	CharacterReactionState GetCurrentState() const override { return CharacterReactionState::Stun; }
private:
	const float time_;
	Vector2 velocity_;
};


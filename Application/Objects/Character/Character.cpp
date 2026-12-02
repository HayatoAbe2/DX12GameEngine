#include "Character.h"
#include "Map/MapCheck.h"
#include "Reaction/Stun/CharacterStun.h"
#include "Reaction/Fall/CharacterFall.h"

void Character::Hit(float damage, const Vector2& from) {
}

void Character::Stun(float time, const Vector2& velocity) {
	// 反応状態を変更
	reaction_ = std::make_unique<CharacterStun>(time, velocity);
}

void Character::Fall() {
	// 反応状態を変更
	reaction_ = std::make_unique<CharacterFall>();

	auto& ctx = GameContext::GetInstance();
	ctx.Audio().SoundPlay(L"Resources/Sounds/SE/fall.mp3", false);
}

void Character::MovePos(const Vector2& velocity) {
	// 速度をもとに移動
	Vector2 pos = ToXZ(transform_.translate);
	for (int i = 0; i < 3; ++i) { // 3回に分ける
		pos.x += velocity.x / 3.0f;
		mapCheck_->ResolveCollisionX(pos, radius_, true);
		pos.y += velocity.y / 3.0f;
		mapCheck_->ResolveCollisionY(pos, radius_, true);
	}

	transform_.translate = { pos.x, transform_.translate.y, pos.y };
}

CharacterReactionState Character::GetCurrentReaction() {
	if (reaction_) {
		return reaction_->GetCurrentState();
	} else {
		return CharacterReactionState::None;
	}
}
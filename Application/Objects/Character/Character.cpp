#include "Character.h"
#include "Sound/SePlayer.h"
#include "Map/MapCheck.h"
#include "Reaction/Stun/CharacterStun.h"
#include "Reaction/Fall/CharacterFall.h"

namespace {
	// 1フレームの移動を何回に分けて壁判定するか(速いときに壁を抜けないように)
	constexpr int kMoveSubSteps = 3;
}

void Character::Hit(float damage, const Vector2& from) {
}

void Character::Stun(float time, const Vector2& velocity) {
	// 反応状態を変更
	reaction_ = std::make_unique<CharacterStun>(time, velocity);
}

void Character::Fall() {
	// 反応状態を変更
	reaction_ = std::make_unique<CharacterFall>();

	SePlayer::Play(L"Resources/Sounds/SE/fall.mp3");
}

bool Character::AddStatusStack(const StatusStack& stack, const StatusModifier& modifier) {
	// 倒れた・落ちているキャラクターには溜まらない
	if (isDead_ || !IsCollidable()) { return false; }
	return statusEffects_.Add(stack, modifier, GetStatusTarget());
}

void Character::UpdateStatusEffects() {
	statusEffects_.UpdateParticle();

	// 倒れている間・落下中は効かない(凍ったままだと、死亡アニメーションや落下が止まる)
	if (isDead_ || !IsCollidable()) {
		statusEffects_.Clear();
		return;
	}

	const float damage = statusEffects_.Update(transform_.translate, radius_);
	if (damage > 0.0f) {
		TakeStatusDamage(damage, "炎上");
		if (isDead_) { statusEffects_.Clear(); }
	}
}

void Character::DrawStatusUI() {
	if (isDead_) { return; }
	statusEffects_.DrawIcon(transform_.translate, radius_);
}

void Character::MovePos(const Vector2& velocity) {
	// 速度をもとに移動
	Vector2 pos = ToXZ(transform_.translate);
	for (int i = 0; i < kMoveSubSteps; ++i) {
		pos.x += velocity.x / float(kMoveSubSteps);
		mapCheck_->ResolveCollisionX(pos, radius_, true);
		pos.y += velocity.y / float(kMoveSubSteps);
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
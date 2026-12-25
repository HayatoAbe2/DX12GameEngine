#include "PlayerDodge.h"
#include "Objects/Character/Player/Player.h"
#include "Map/MapCheck.h"
#include "Objects/Character/Player/PlayerTuning.h"
#include <algorithm>
#include <cmath>
#include <numbers>

PlayerDodge::PlayerDodge() {
	const PlayerTuning& tuning = PlayerTuning::Get();
	// 時間が0以下だと速さが求まらないので、最低限の時間にする
	constexpr float kMinDuration = 0.01f;
	const float duration = (std::max)(tuning.dodgeDuration, kMinDuration);
	speed_ = tuning.dodgeDistance / duration;
	timer_.Start(duration);
}

bool PlayerDodge::Update(Player* player, MapCheck* mapCheck) {
	auto& ctx = GameContext::GetInstance();
	Transform transform = player->GetTransform();
	direction_ = Normalize(player->GetVelocity());
	Vector3 velocity = direction_ * speed_ * ctx.GetDeltatime();
	Vector2 pos = { transform.translate.x, transform.translate.z };
	for (int i = 0; i < kMoveSubSteps; ++i) {
		pos.x += velocity.x / float(kMoveSubSteps);
		mapCheck->ResolveCollisionX(pos, player->GetRadius(), true);
		pos.y += velocity.z / float(kMoveSubSteps);
		mapCheck->ResolveCollisionY(pos, player->GetRadius(), true);
	}
	transform.translate.x = pos.x;
	transform.translate.z = pos.y;
	player->SetPosition(ToXZ(transform.translate));

	timer_.Update();
	if (timer_.GetState() != TimerState::Finished) {
		return false;
	}

	if (mapCheck->IsFall(pos)) {
		player->Fall();
	}
	return true;
}

#include "EnemyIdle.h"
#include "RunRandom/RunRandom.h"
#include "Objects/Character/Player/Player.h"
#include "Map/MapCheck.h"
#include "Objects/Character/Enemy/EnemyActionState/EnemyApproach/EnemyApproach.h"
#include "Objects/Character/Enemy/EnemyTuning.h"

void EnemyIdle::Update(Enemy* enemy, Player* player, MapCheck* mapCheck, BulletManager* bulletManager) {
	const EnemyTuning& tuning = EnemyTuning::Get();

	if (Length(player->GetTransform().translate - enemy->GetTransform().translate) < enemy->GetStatus().defaultSearchRadius) {
		if (mapCheck->EnemyCanSeePlayer(enemy->GetTransform().translate, player->GetTransform().translate)) {
			// 発見
			enemy->SetState(std::move(std::make_unique<EnemyApproach>()));
			return;
		}
	}

	// プレイヤーを見つけてない
	if (randomTimer_.GetState() == TimerState::Idle) {
		randomTimer_.Start(RunRandom::Get().Float(RandomStream::AI, tuning.idleStopTimeMin, tuning.idleStopTimeMax));
	}

	if (isMoving_) {
		randomTimer_.Update();
		if (randomTimer_.GetState() == TimerState::Finished) {
			isMoving_ = false;
			randomTimer_.Start(RunRandom::Get().Float(RandomStream::AI, tuning.idleStopTimeMin, tuning.idleStopTimeMax));
			velocity_ = {};
		}
	} else {
		randomTimer_.Update();
		if (randomTimer_.GetState() == TimerState::Finished) {
			isMoving_ = true;
			randomTimer_.Start(RunRandom::Get().Float(RandomStream::AI, tuning.idleMoveTimeMin, tuning.idleMoveTimeMax));

			Vector2 direction = Normalize(Vector2{ RunRandom::Get().Float(RandomStream::AI, -1,1), RunRandom::Get().Float(RandomStream::AI, -1,1) });
			velocity_.x = direction.x * enemy->GetStatus().moveSpeed * tuning.idleMoveSpeedRate;
			velocity_.z = direction.y * enemy->GetStatus().moveSpeed * tuning.idleMoveSpeedRate;

			if (velocity_.x != 0 || velocity_.z != 0) {
				Transform transform = enemy->GetTransform();
				transform.rotate = { 0,-std::atan2(velocity_.z, velocity_.x) + std::numbers::pi_v<float> / 2.0f,0 };
				enemy->SetTransform(transform);
			}
		}
	}
}

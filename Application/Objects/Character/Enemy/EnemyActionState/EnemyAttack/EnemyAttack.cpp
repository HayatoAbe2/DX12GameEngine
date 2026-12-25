#include "EnemyAttack.h"
#include "RunRandom/RunRandom.h"
#include "Objects/Character/Player/Player.h"
#include "Objects/Character/Enemy/EnemyActionState/EnemyApproach/EnemyApproach.h"
#include "Map/MapCheck.h"
#include "Objects/Character/Enemy/EnemyTuning.h"
#include <algorithm>

void EnemyAttack::Update(Enemy* enemy, Player* player, MapCheck* mapCheck, BulletManager* bulletManager) {
	auto& ctx = GameContext::GetInstance();
	Transform transform = enemy->GetTransform();
	Timer& attackTimer = enemy->GetAttackTimer();
	const EnemyTuning& tuning = EnemyTuning::Get();
	constexpr float kMinWindupTime = 0.01f; // 0で割らないように
	const float attackMotionStart = (std::max)(tuning.attackWindupTime, kMinWindupTime);

	float remain = attackTimer.GetRemaining();

	// 攻撃の予備動作に入る前に、壁越しになっていたら攻撃をやめて迂回する
	if (remain > attackMotionStart) {
		sightCheckTimer_ -= ctx.GetDeltatime();
		if (sightCheckTimer_ <= 0.0f) {
			sightCheckTimer_ = kSightCheckInterval;
			if (mapCheck->EnemyCanSeePlayer(transform.translate, player->GetTransform().translate)) {
				lostSightCount_ = 0;
			} else if (++lostSightCount_ >= kLostSightLimit) {
				// 攻撃を一旦やめる
				transform.scale = { 1,1,1 };
				enemy->SetTransform(transform);
				enemy->SetState(std::make_unique<EnemyApproach>());
				return;
			}
		}
	}
	if (remain <= attackMotionStart) {
		// 攻撃前警告(スケール変更)
		float sizeEase;
		if (remain < attackMotionStart / 2) {
			float t = (1 - float(attackMotionStart - remain) / float(attackMotionStart)) * 2;
			sizeEase = EaseIn(1.0f, tuning.attackWindupScale, t);
		} else {
			float t = float(attackMotionStart - remain) / float(attackMotionStart) * 2;
			sizeEase = EaseIn(1.0f, tuning.attackWindupScale, t);
		}
		transform.scale = { sizeEase,sizeEase,sizeEase };

		Vector3 direction = Normalize(velocity_);
		EnemyStatus status = enemy->GetStatus();
		velocity_.x = direction.x * status.moveSpeed * (1.0f - enemy->GetCurrentWeapon()->GetData().stats.weight);
		velocity_.z = direction.z * status.moveSpeed * (1.0f - enemy->GetCurrentWeapon()->GetData().stats.weight);
	} else {
		// 攻撃の向き
		Vector2 attackDirection = ToXZ(Normalize(player->GetTransform().translate - transform.translate));
		transform.rotate = { 0,-std::atan2(attackDirection.y, attackDirection.x) + std::numbers::pi_v<float> / 2.0f,0 };
		enemy->SetAttackDir(attackDirection);
		enemy->SetAttackTarget(ToXZ(player->GetTransform().translate));

		if (rotateTimer_.GetState() != TimerState::Running) {
			// 方向転換の間隔
			rotateTimer_.Start(RunRandom::Get().Float(RandomStream::AI, tuning.attackMoveIntervalMin, tuning.attackMoveIntervalMax));

			// 移動
			Vector2 direction = Normalize(Vector2{ RunRandom::Get().Float(RandomStream::AI, -1,1), RunRandom::Get().Float(RandomStream::AI, -1,1) });
			EnemyStatus status = enemy->GetStatus();
			velocity_.x = direction.x * status.moveSpeed;
			velocity_.z = direction.y * status.moveSpeed;
		}

		rotateTimer_.Update();
	}

	// 弾が出るタイミングに合わせて、攻撃アニメーションを先に再生し始める
	enemy->UpdateAttackAnimation();

	// 攻撃タイマー
	if (attackTimer.GetState() == TimerState::Finished || enemy->IsAttacking()) {
		enemy->Attack(bulletManager);
	} else {
		attackTimer.Update();
	}

	enemy->SetTransform(transform);
}

// EaseInBackの数値調整版
float EnemyAttack::EaseIn(float start, float end, float t) {
	if (t > 1.0f)t = 1.0f;
	else if (t < 0.0f)t = 0.0f;

	float easedT = 1.0f - cosf((t * std::numbers::pi_v<float>) / 2.0f);
	return (1.0f - easedT) * start + easedT * end;
}

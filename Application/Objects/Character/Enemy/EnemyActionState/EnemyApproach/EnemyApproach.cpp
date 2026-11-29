#include "EnemyApproach.h"
#include "Objects/Character/Enemy/EnemyActionState/EnemyAttack/EnemyAttack.h"
#include "Objects/Character/Player/Player.h"
#include "Map/MapCheck.h"

#include <algorithm>
#include <cmath>
#include <numbers>

void EnemyApproach::Update(Enemy* enemy, Player* player, MapCheck* mapCheck, BulletManager* bulletManager) {
	auto& ctx = GameContext::GetInstance();

	if (rotateTimer_.GetState() != TimerState::Running) {
		// 方向転換の間隔(迂回路の組み直しもこの間隔で行う)
		rotateTimer_.Start(ctx.RandomFloat(minRotateTimer_, maxRotateTimer_));

		const Vector3 enemyPos = enemy->GetTransform().translate;
		const Vector3 playerPos = player->GetTransform().translate;
		const bool inAttackRange = Length(playerPos - enemyPos) <= enemy->GetStatus().attackRadius;

		// 攻撃範囲内で、壁に遮られていなければ攻撃に移行
		if (inAttackRange && mapCheck->EnemyCanSeePlayer(enemyPos, playerPos)) {
			StartAttack(enemy, player);
			return;
		}

		// 直進できなければ迂回路を探す
		UpdateRoute(enemy, player, mapCheck);

		if (path_.empty()) {
			if (inAttackRange) {
				// 壁越しだが迂回路もないので、そのまま攻撃に移行
				StartAttack(enemy, player);
				return;
			}
			// 直進
			SteerTo(enemy, ToXZ(playerPos));
		}
	}

	// 迂回中は、曲がり角を通り過ぎないよう毎フレーム向きを合わせる
	if (!path_.empty()) {
		FollowRoute(enemy);
	}

	rotateTimer_.Update();
}

void EnemyApproach::StartAttack(Enemy* enemy, Player* player) {
	enemy->SetState(std::make_unique<EnemyAttack>());

	Weapon* weapon = enemy->GetCurrentWeapon();
	if (weapon) {
		enemy->GetAttackTimer().Start(weapon->GetData().stats.shootCoolTime);
	}

	// 攻撃の向き
	Vector2 attackDirection = ToXZ(Normalize(player->GetTransform().translate - enemy->GetTransform().translate));
	enemy->SetAttackDir(attackDirection);
}

void EnemyApproach::UpdateRoute(Enemy* enemy, Player* player, MapCheck* mapCheck) {
	const Vector2 from = ToXZ(enemy->GetTransform().translate);
	const Vector2 to = ToXZ(player->GetTransform().translate);
	const EnemyStatus status = enemy->GetStatus();

	path_.clear();
	pathIndex_ = 0;

	// 直進できるなら迂回しない
	if (mapCheck->CanWalkStraight(from, to, status.radius, status.canFly)) { return; }

	// 迂回路が見つからなければ path_ は空のまま(直進になる)
	mapCheck->FindPath(from, to, status.radius, status.canFly, path_);
}

void EnemyApproach::FollowRoute(Enemy* enemy) {
	const float deltaTime = GameContext::GetInstance().GetDeltatime();
	const Vector2 pos = ToXZ(enemy->GetTransform().translate);

	// 点に着いたら次の点へ。1フレームに動く距離の2倍までは着いたとみなす(通り過ぎて点の周りを回らないため)
	const float reach = (std::max)(kReachDistance, enemy->GetStatus().moveSpeed * deltaTime * 2.0f);
	while (pathIndex_ < path_.size() && Length(path_[pathIndex_] - pos) <= reach) {
		++pathIndex_;
	}

	// 最後の点に着いた。次の判断までは、いまの向きのまま進む
	if (pathIndex_ >= path_.size()) {
		path_.clear();
		pathIndex_ = 0;
		return;
	}

	SteerTo(enemy, path_[pathIndex_]);
}

void EnemyApproach::SteerTo(Enemy* enemy, const Vector2& target) {
	const Vector2 direction = Normalize(target - ToXZ(enemy->GetTransform().translate));
	velocity_ = Vector3{ direction.x, 0, direction.y } * enemy->GetStatus().moveSpeed;

	if (velocity_.x != 0 || velocity_.z != 0) {
		Transform transform = enemy->GetTransform();
		transform.rotate = { 0,-std::atan2(velocity_.z, velocity_.x) + std::numbers::pi_v<float> / 2.0f,0 };
		enemy->SetTransform(transform);
	}
}

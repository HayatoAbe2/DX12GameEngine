#include "EnemyApproach.h"
#include "RunRandom/RunRandom.h"
#include "Objects/Character/Enemy/EnemyActionState/EnemyAttack/EnemyAttack.h"
#include "Objects/Character/Player/Player.h"
#include "Map/MapCheck.h"
#include "Objects/Character/Enemy/EnemyTuning.h"

#include <algorithm>
#include <cmath>
#include <numbers>

void EnemyApproach::Update(Enemy* enemy, Player* player, MapCheck* mapCheck, BulletManager* bulletManager) {

	if (rotateTimer_.GetState() != TimerState::Running) {
		// 方向転換の間隔(迂回路の組み直しもこの間隔で行う)
		rotateTimer_.Start(RunRandom::Get().Float(RandomStream::AI, EnemyTuning::Get().approachTurnIntervalMin, EnemyTuning::Get().approachTurnIntervalMax));

		const Vector3 enemyPos = enemy->GetTransform().translate;
		const Vector3 playerPos = player->GetTransform().translate;
		const bool inAttackRange = Length(playerPos - enemyPos) <= enemy->GetStatus().attackRadius;

		// 攻撃範囲内で、壁に遮られていなければ攻撃に移行
		if (inAttackRange && enemy->HasAttackLine(mapCheck, playerPos)) {
			StartAttack(enemy, player);
			return;
		}
		// 動かない敵は、攻撃範囲に入ってくるのを待つ
		if (enemy->GetStatus().isFixed) { return; }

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
	enemy->ResetAttackAnimation();

	if (enemy->CanAttack()) {
		enemy->GetAttackTimer().Start(enemy->GetFirstAttackWait());
	}

	// 攻撃の向き
	Vector2 attackDirection = ToXZ(Normalize(player->GetTransform().translate - enemy->GetTransform().translate));
	enemy->SetAttackDir(attackDirection);
	enemy->SetAttackTarget(ToXZ(player->GetTransform().translate));
}

void EnemyApproach::UpdateRoute(Enemy* enemy, Player* player, MapCheck* mapCheck) {
	const Vector2 from = ToXZ(enemy->GetTransform().translate);
	const Vector2 to = ToXZ(player->GetTransform().translate);
	const EnemyStatus status = enemy->GetStatus();

	// 前回の経路の残り
	const std::vector<Vector2> previous(path_.begin() + (std::min)(pathIndex_, path_.size()), path_.end());
	path_.clear();
	pathIndex_ = 0;

	// 直進できるなら迂回しない
	if (mapCheck->CanWalkStraight(from, to, status.radius, status.canFly)) { return; }

	// 迂回路が見つからなければ path_ は空のまま(直進になる)
	std::vector<Vector2> next;
	if (!mapCheck->FindPath(from, to, status.radius, status.canFly, next) || next.empty()) { return; }
	path_ = next;

	// 壁の端など、上回り/下回りがほぼ同じ距離のとき、組み直しで急に引き返さないよう前回の経路を続ける
	if (!previous.empty() && Dot(Normalize(previous.front() - from), Normalize(next.front() - from)) < 0.0f
		&& RouteLength(from, previous) + Length(to - previous.back()) <= RouteLength(from, next) * kKeepRouteRatio
		&& mapCheck->CanWalkStraight(from, previous.front(), status.radius, status.canFly)) {
		path_ = previous;
	}
}

float EnemyApproach::RouteLength(Vector2 from, const std::vector<Vector2>& route) {
	float length = 0.0f;
	for (const Vector2& point : route) {
		length += Length(point - from);
		from = point;
	}
	return length;
}

void EnemyApproach::FollowRoute(Enemy* enemy) {
	const float deltaTime = GameContext::GetInstance().GetDeltatime();
	const Vector2 pos = ToXZ(enemy->GetTransform().translate);

	// 点に着いたら次の点へ。1フレームに動く距離の kReachFrameRate 倍までは着いたとみなす
	const float reach = (std::max)(kReachDistance, enemy->GetStatus().moveSpeed * deltaTime * kReachFrameRate);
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

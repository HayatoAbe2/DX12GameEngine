#pragma once
#include "Objects/Character/Enemy/Enemy.h"

/// <summary>
/// 攻撃と待ち時間待機
/// </summary>
class EnemyAttack : public EnemyActionState {
public:
	void Update(Enemy* enemy, Player* player, MapCheck* mapCheck, BulletManager* bulletManager) override;

private:
	// 予備動作(膨らむ)の時間・大きさ、移動の向きを変える間隔は EnemyTuning(調整値)
	float EaseIn(float start, float end, float t);

	// プレイヤーのほうを向いて、攻撃の向き・位置を合わせる
	void FacePlayer(Enemy* enemy, Player* player, Transform& transform);
	// 一定の間隔で移動の向きを変える
	void Wander(float moveSpeed);

	// 方向転換
	Timer rotateTimer_;
	Vector2 moveDirection_{};

	// 壁越しになったら、迂回して接近し直す
	float sightCheckTimer_ = 0.0f;
	int lostSightCount_ = 0;
	static constexpr float kSightCheckInterval = 0.2f;
	static constexpr int kLostSightLimit = 2; // 連続で見失った回数がこれに達したら接近へ戻る
};



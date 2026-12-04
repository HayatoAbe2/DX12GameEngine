#pragma once
#include "Objects/Character/Enemy/Enemy.h"

/// <summary>
/// 敵の待機状態
/// </summary>
class EnemyIdle : public EnemyActionState {
public:
	void Update(Enemy* enemy, Player* player, MapCheck* mapCheck, BulletManager* bulletManager) override;

private:
	bool isMoving_ = false;
	Timer randomTimer_;
	// 歩く・止まる時間と、うろうろする速さは EnemyTuning(調整値)
};


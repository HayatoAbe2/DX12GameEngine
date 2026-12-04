#pragma once
#include "Objects/Character/Enemy/Enemy.h"

/// <summary>
/// 攻撃範囲までの接近
/// 壁や穴(飛行しない場合)で直進できないときは、経路探索(A*)で迂回する
/// </summary>
class EnemyApproach : public EnemyActionState{
public:
	void Update(Enemy* enemy, Player* player, MapCheck* mapCheck, BulletManager* bulletManager) override;

private:
	// 攻撃状態へ移る
	void StartAttack(Enemy* enemy, Player* player);
	// 直進できなければ迂回路を探す(見つからない/不要なら path_ は空のまま = 直進)
	void UpdateRoute(Enemy* enemy, Player* player, MapCheck* mapCheck);
	static float RouteLength(Vector2 from, const std::vector<Vector2>& route);
	// 迂回路を毎フレームたどる
	void FollowRoute(Enemy* enemy);
	// target(ワールドXZ)へ向かう速度と向きを設定
	void SteerTo(Enemy* enemy, const Vector2& target);

	// 方向転換の間隔は EnemyTuning(調整値)
	Timer rotateTimer_;

	// 迂回路(ワールドXZ)。pathIndex_ の点から順に向かう
	std::vector<Vector2> path_;
	size_t pathIndex_ = 0;
	// 経路の点に着いたとみなす距離
	// 曲がり角の手前で曲がり始めることによる経路からのずれが、PathFinder の余白より小さくなるようにしてある
	static constexpr float kReachDistance = 0.2f;
	// 1フレームに動く距離の何倍までを、着いたとみなすか
	static constexpr float kReachFrameRate = 2.0f;
	// 前回の経路が新しい経路の何倍までなら、引き返さず前回の経路を続けるか
	static constexpr float kKeepRouteRatio = 1.5f;
};


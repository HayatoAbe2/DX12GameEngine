#pragma once
#define NOMINMAX
#include "MapTile.h"
#include "GameCommon.h"
#include "Timer/Timer.h"
#include "Map/Room/RoomData.h"

class Player;

/// <summary>
/// マップとの衝突判定
/// </summary>
class MapCheck {
public:
	MapCheck(const std::vector<std::vector<Tile>>& map, float tileSize);
	void Reset(const std::vector<std::vector<Tile>>& map, float tileSize);

	// 変更の反映
	void Update(const std::vector<std::vector<Tile>>& map);

	// 衝突判定と座標修正
	bool ResolveCollisionX(Vector2& pos, float radius, bool isFlying) const;
	bool ResolveCollisionY(Vector2& pos, float radius, bool isFlying) const;

	// 壁に接触
	bool IsHitWall(const Vector2& pos, float radius) const;
	// 落下判定
	bool IsFall(const Vector2& pos) const;
	// ゴール判定
	bool IsGoal(const Vector2& pos, float radius, bool canGoal) const;
	// 敵からの視認
	bool EnemyCanSeePlayer(const Vector3& enemyPos, const Vector3& playerPos) const;
	// start から end への線分が、壁(戦闘中はバリアも)に最初に入る位置の割合(0〜1)。当たらなければ 1 より大きい値
	float LineHitWall(const Vector2& start, const Vector2& end) const;

	// start から goal まで、壁(戦闘中はバリアも)と、飛行しないなら穴を避けた経路を探す(A*)
	// outPath には start の次の点から goal までの点(ワールドXZ)が入る。見つからなければ false
	bool FindPath(const Vector2& start, const Vector2& goal, float radius, bool canFly, std::vector<Vector2>& outPath) const;
	// 半径 radius のキャラが、start から goal まで直進して壁や穴に当たらないか
	bool CanWalkStraight(const Vector2& start, const Vector2& goal, float radius, bool canFly) const;

	// 部屋状態セット
	void SetRoomState(RoomState roomState);

private:	
	int WorldToMapX(float x) const;
	int WorldToMapY(float y) const;

	std::vector<std::vector<Tile>> map_;
	float tileSize_ = 0;
	RoomState roomState_;

	// バリアの出現タイマー
	Timer barrierAppierTimer_;
	Timer barrierDisappierTimer_;
	const float kBarrierAppierTime = 0.3f;
	const float kBarrierDisappierTime = 0.3f;
};


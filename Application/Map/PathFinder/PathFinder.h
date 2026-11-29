#pragma once
#include "GameCommon.h"
#include "Map/MapTile.h"

/// <summary>
/// マップ上の経路探索(A*)
/// 通れるかどうかは MapCheck::ResolveCollision と同じ基準にしてある。
///  - 壁・ゴールは通れない
///  - 戦闘中のバリアは通れない(戦闘中でなければ通れる)
///  - 穴(床なし)は、飛行する場合だけ通れる
/// </summary>
class PathFinder {
public:
	/// <param name="map">マップ(MapCheck が持っているもの)</param>
	/// <param name="tileSize">タイル1枚の大きさ</param>
	/// <param name="isBarrierActive">戦闘中バリアが壁として働いているか</param>
	PathFinder(const std::vector<std::vector<Tile>>& map, float tileSize, bool isBarrierActive);

	/// <summary>
	/// start から goal までの経路を探す
	/// </summary>
	/// <param name="start">開始位置(ワールドXZ)</param>
	/// <param name="goal">目標位置(ワールドXZ)</param>
	/// <param name="radius">キャラの半径</param>
	/// <param name="canFly">飛行する(穴を通れる)</param>
	/// <param name="outPath">start の次の点から goal までの点(ワールドXZ)。曲がり角だけに間引いてある</param>
	/// <returns>見つかったら true(見つからなければ outPath は空)</returns>
	bool FindPath(const Vector2& start, const Vector2& goal, float radius, bool canFly, std::vector<Vector2>& outPath) const;

	/// <summary>
	/// 半径 radius のキャラが、start から goal まで直進して壁や穴に当たらないか
	/// </summary>
	bool CanWalkStraight(const Vector2& start, const Vector2& goal, float radius, bool canFly) const;

private:
	int ToCellX(float x) const;
	int ToCellY(float y) const;
	Vector2 ToWorld(int x, int y) const;

	// 壁・ゴール・戦闘中のバリア・マップ外
	bool IsSolid(int x, int y) const;
	// 床がない
	bool IsHole(int x, int y) const;

	// 半径が半タイルを超える分だけ、隣のタイルも空いている必要がある(その枚数)
	int ClearanceCells(float radius) const;
	// そのタイルの中心にキャラが立てるか
	bool IsWalkable(int x, int y, int clearance, bool canFly) const;
	// 壁・穴から margin だけ余白を空けて、start から goal まで直進できるか
	bool IsClear(const Vector2& start, const Vector2& goal, float radius, bool canFly, float margin) const;
	// pos のタイルが通れなければ、近くの通れるタイルを探す
	// requireClearHop: pos からそのタイルの中心まで直進できるものだけを選ぶ(スタート用)
	bool FindNearestWalkable(const Vector2& pos, int clearance, float radius, bool canFly, bool requireClearHop, int& outX, int& outY) const;

	const std::vector<std::vector<Tile>>& map_;
	float tileSize_ = 0.0f;
	bool isBarrierActive_ = false;
	int width_ = 0;
	int height_ = 0;
};

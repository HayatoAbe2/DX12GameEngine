#include "MapCheck.h"
#include "MapTile.h"
#include "Map/PathFinder/PathFinder.h"
#include "Objects/Character/Player/Player.h"
#include <algorithm>
#include <cmath>

MapCheck::MapCheck(const std::vector<std::vector<Tile>>& map, float tileSize) : map_(map), tileSize_(tileSize){
}

void MapCheck::Reset(const std::vector<std::vector<Tile>>& map, float tileSize){
	map_ = map;
	tileSize_ = tileSize;
}

void MapCheck::Update(const std::vector<std::vector<Tile>>& map) {
	map_ = map;

	auto& ctx = GameContext::GetInstance();
	auto& scene = ctx.Scene();

	// 戦闘中バリアの出現・消滅
	std::vector<InstancedModel*> models;
	for (auto& obj : scene.GetCurrentScene()->GetObjects()) {
		if (dynamic_cast<InstancedModel*>(obj)) {
			auto* model = dynamic_cast<InstancedModel*>(obj);
			models.push_back(model);
		}
	}
	for (auto& model : models) {
		if (model->tag == "barrier") {
			auto t = model->GetTransforms();
			for (int i = 0; i < int(t.size()); ++i) {
				float rate = 0.0f;
				if (IsBarrierActive(roomState_)) {
					rate = 1.0f - barrierAppierTimer_.GetRemaining() / kBarrierAppierTime;
				} else if(roomState_ == RoomState::Cleared){
					rate = barrierDisappierTimer_.GetRemaining() / kBarrierDisappierTime;
				}

				float scale = rate * tileSize_;
				model->SetScale(i, Vector3{scale, scale, scale});
			}
		} else if (model->tag == kClosedBarrierTag) {
			// 使わない出口をふさぐバリアは、戦闘に関係なく常に出ている
			for (int i = 0; i < model->GetNumInstance(); ++i) {
				model->SetScale(i, Vector3{ tileSize_, tileSize_, tileSize_ });
			}
		}
	}

	barrierAppierTimer_.Update();
	barrierDisappierTimer_.Update();
}

int MapCheck::WorldToMapX(float x) const {
	return static_cast<int>(std::floor(x / tileSize_ + 0.5f)) + static_cast<int>(map_[0].size()) / 2;
}

int MapCheck::WorldToMapY(float y) const {
	return static_cast<int>(std::floor(y / tileSize_ + 0.5f)) + static_cast<int>(map_.size()) / 2;
}

bool MapCheck::ResolveCollisionX(Vector2& pos, float radius, bool isFlying) const {
	bool isHit = false;
	int mapH = static_cast<int>(map_.size());
	int mapW = static_cast<int>(map_[0].size());

	// キャラのAABB（更新後）
	float charMinX = pos.x - radius;
	float charMaxX = pos.x + radius;
	float charMinY = pos.y - radius;
	float charMaxY = pos.y + radius;

	// 衝突しそうな範囲だけループ（効率化）
	int startY = std::max(0, WorldToMapY(charMinY));
	int endY = std::min(mapH - 1, WorldToMapY(charMaxY));
	int startX = std::max(0, WorldToMapX(charMinX));
	int endX = std::min(mapW - 1, WorldToMapX(charMaxX));

	for (int y = startY; y <= endY; ++y) {
		for (int x = startX; x <= endX; ++x) {
			if (map_[y][x] == Tile::Floor) continue;
			if (map_[y][x] == Tile::None) {
				if (isFlying) { continue; }

				// 中心で判定
				charMinX = pos.x - 0.1f;
				charMaxX = pos.x + 0.1f;
				charMinY = pos.y - 0.1f;
				charMaxY = pos.y + 0.1f;
			} else {
				charMinX = pos.x - radius;
				charMaxX = pos.x + radius;
				charMinY = pos.y - radius;
				charMaxY = pos.y + radius;
			}
			if (!IsBarrierActive(roomState_) && map_[y][x] == Tile::CombatWall) continue;

			// タイルAABB
			float tileCenterX = (x - mapW / 2) * tileSize_;
			float tileCenterY = (y - mapH / 2) * tileSize_;

			float tileMinX = tileCenterX - tileSize_ * 0.5f;
			float tileMaxX = tileCenterX + tileSize_ * 0.5f;
			float tileMinY = tileCenterY - tileSize_ * 0.5f;
			float tileMaxY = tileCenterY + tileSize_ * 0.5f;

			// Y方向が重なってなければ無視（X軸解決なので）
			if (charMaxY <= tileMinY || charMinY >= tileMaxY) continue;

			// X方向重なり
			float overlapX = std::min(charMaxX, tileMaxX) - std::max(charMinX, tileMinX);
			if (overlapX > 0.0f) {
				float tileCenterX = (tileMinX + tileMaxX) * 0.5f;

				if (pos.x > tileCenterX)
					pos.x += (tileMaxX - charMinX); // 壁の右側にいる → 右に押す
				else
					pos.x -= (charMaxX - tileMinX); // 壁の左側にいる → 左に押す

				// 押し戻したのでAABB更新
				charMinX = pos.x - radius;
				charMaxX = pos.x + radius;

				isHit = true;
			}
		}
	}

	// --- マップ外チェック ---
	float minX = -mapW * tileSize_ * 0.5f;
	float maxX = mapW * tileSize_ * 0.5f;

	pos.x = std::clamp(pos.x, minX + radius, maxX - radius);

	return isHit;
}

bool MapCheck::ResolveCollisionY(Vector2& pos, float radius, bool isFlying) const {
	bool isHit = false;
	int mapH = static_cast<int>(map_.size());
	int mapW = static_cast<int>(map_[0].size());

	float charMinX = pos.x - radius;
	float charMaxX = pos.x + radius;
	float charMinY = pos.y - radius;
	float charMaxY = pos.y + radius;

	int startY = std::max(0, WorldToMapY(charMinY));
	int endY = std::min(mapH - 1, WorldToMapY(charMaxY));
	int startX = std::max(0, WorldToMapX(charMinX));
	int endX = std::min(mapW - 1, WorldToMapX(charMaxX));

	for (int y = startY; y <= endY; ++y) {
		for (int x = startX; x <= endX; ++x) {
			if (map_[y][x] == Tile::Floor) continue;
			if (map_[y][x] == Tile::None) {
				if (isFlying) { continue; }

				// 中心で判定
				charMinX = pos.x - 0.1f;
				charMaxX = pos.x + 0.1f;
				charMinY = pos.y - 0.1f;
				charMaxY = pos.y + 0.1f;
			} else {
				charMinX = pos.x - radius;
				charMaxX = pos.x + radius;
				charMinY = pos.y - radius;
				charMaxY = pos.y + radius;
			}
			if (!IsBarrierActive(roomState_) && map_[y][x] == Tile::CombatWall) continue;

			float tileCenterX = (x - mapW / 2) * tileSize_;
			float tileCenterY = (y - mapH / 2) * tileSize_;

			float tileMinX = tileCenterX - tileSize_ * 0.5f;
			float tileMaxX = tileCenterX + tileSize_ * 0.5f;
			float tileMinY = tileCenterY - tileSize_ * 0.5f;
			float tileMaxY = tileCenterY + tileSize_ * 0.5f;

			// X方向が重なっていなければ無視
			if (charMaxX <= tileMinX || charMinX >= tileMaxX) continue;

			// Y方向重なり
			float overlapY = std::min(charMaxY, tileMaxY) - std::max(charMinY, tileMinY);
			if (overlapY > 0.0f) {
				float tileCenterY = (tileMinY + tileMaxY) * 0.5f;

				// 押し戻し方向
				if (pos.y > tileCenterY)
					pos.y += (tileMaxY - charMinY);
				else
					pos.y -= (charMaxY - tileMinY);

				// AABB更新
				charMinY = pos.y - radius;
				charMaxY = pos.y + radius;

				isHit = true;
			}
		}
	}

	// マップ外チェック
	float minY = -mapH * tileSize_ * 0.5f;
	float maxY = mapH * tileSize_ * 0.5f;

	pos.y = std::clamp(pos.y, minY + radius, maxY - radius);

	return isHit;
}

bool MapCheck::IsHitWall(const Vector2& pos, float radius) const {
	int mapH = static_cast<int>(map_.size());
	int mapW = static_cast<int>(map_[0].size());

	// キャラのAABB（更新後）
	float charMinX = pos.x - radius;
	float charMaxX = pos.x + radius;
	float charMinY = pos.y - radius;
	float charMaxY = pos.y + radius;

	// 衝突しそうな範囲
	int startY = std::max(0, WorldToMapY(charMinY));
	int endY = std::min(mapH - 1, WorldToMapY(charMaxY));
	int startX = std::max(0, WorldToMapX(charMinX));
	int endX = std::min(mapW - 1, WorldToMapX(charMaxX));

	for (int y = startY; y <= endY; ++y) {
		for (int x = startX; x <= endX; ++x) {
			if (map_[y][x] == Tile::Floor) continue;
			if (map_[y][x] == Tile::None) continue;
			if (!IsBarrierActive(roomState_) && map_[y][x] == Tile::CombatWall) continue;

			// タイルAABB
			float tileCenterX = (x - mapW / 2) * tileSize_;
			float tileCenterY = (y - mapH / 2) * tileSize_;

			float tileMinX = tileCenterX - tileSize_ * 0.5f;
			float tileMaxX = tileCenterX + tileSize_ * 0.5f;
			float tileMinY = tileCenterY - tileSize_ * 0.5f;
			float tileMaxY = tileCenterY + tileSize_ * 0.5f;

			// 重なっていれば衝突
			if (charMaxX > tileMinX && charMinX < tileMaxX &&
				charMaxY > tileMinY && charMinY < tileMaxY) {
				return true;
			}
		}
	}
	return false;
}

bool MapCheck::IsFall(const Vector2& pos) const {
	int mapH = static_cast<int>(map_.size());
	int mapW = static_cast<int>(map_[0].size());

	// キャラのAABB（更新後）
	float charMinX = pos.x - 0.1f;
	float charMaxX = pos.x + 0.1f;
	float charMinY = pos.y - 0.1f;
	float charMaxY = pos.y + 0.1f;

	// 衝突しそうな範囲
	int startY = std::max(0, WorldToMapY(charMinY));
	int endY = std::min(mapH - 1, WorldToMapY(charMaxY));
	int startX = std::max(0, WorldToMapX(charMinX));
	int endX = std::min(mapW - 1, WorldToMapX(charMaxX));

	for (int y = startY; y <= endY; ++y) {
		for (int x = startX; x <= endX; ++x) {
			if (map_[y][x] != Tile::None) {

				return false;
			}
		}
	}
	return true;
}

bool MapCheck::IsGoal(const Vector2& pos, float radius, bool canGoal) const {
	if (!canGoal) { return false; }

	int mapH = static_cast<int>(map_.size());
	int mapW = static_cast<int>(map_[0].size());

	// キャラのAABB（更新後）
	float charMinX = pos.x - radius - 0.1f;
	float charMaxX = pos.x + radius;
	float charMinY = pos.y - radius - 0.1f;
	float charMaxY = pos.y + radius;

	// 衝突しそうな範囲
	int startY = std::max(0, WorldToMapY(charMinY));
	int endY = std::min(mapH - 1, WorldToMapY(charMaxY));
	int startX = std::max(0, WorldToMapX(charMinX));
	int endX = std::min(mapW - 1, WorldToMapX(charMaxX));

	for (int y = startY; y <= endY; ++y) {
		for (int x = startX; x <= endX; ++x) {
			if (map_[y][x] == Tile::Goal) {

				// タイルAABB
				float tileCenterX = (x - mapW / 2) * tileSize_;
				float tileCenterY = (y - mapH / 2) * tileSize_;

				float tileMinX = tileCenterX - tileSize_ * 0.6f;
				float tileMaxX = tileCenterX + tileSize_ * 0.6f;
				float tileMinY = tileCenterY - tileSize_ * 0.6f;
				float tileMaxY = tileCenterY + tileSize_ * 0.6f;

				// 重なっていれば衝突
				if (charMaxX > tileMinX && charMinX < tileMaxX &&
					charMaxY > tileMinY && charMinY < tileMaxY) {
					return true;
				}
			}
		}
	}
	return false;
}

bool MapCheck::EnemyCanSeePlayer(const Vector3& enemyPos, const Vector3& playerPos) const {
	return LineHitWall(ToXZ(enemyPos), ToXZ(playerPos)) > 1.0f;
}

float MapCheck::LineHitWall(const Vector2& start, const Vector2& end) const {
	constexpr float kNoHit = 2.0f;
	if (map_.empty() || map_[0].empty()) { return kNoHit; }

	// XZ平面上の線分(t=0 が start、t=1 が end)と、遮るタイルの四角が交わるか調べる
	const float ox = start.x;
	const float oz = start.y;
	const float dx = end.x - start.x;
	const float dz = end.y - start.y;

	const int mapH = static_cast<int>(map_.size());
	const int mapW = static_cast<int>(map_[0].size());
	const bool barrierActive = IsBarrierActive(roomState_);

	// 線分が通りうるタイルの範囲だけ調べる
	const int minX = std::clamp((std::min)(WorldToMapX(ox), WorldToMapX(ox + dx)) - 1, 0, mapW - 1);
	const int maxX = std::clamp((std::max)(WorldToMapX(ox), WorldToMapX(ox + dx)) + 1, 0, mapW - 1);
	const int minY = std::clamp((std::min)(WorldToMapY(oz), WorldToMapY(oz + dz)) - 1, 0, mapH - 1);
	const int maxY = std::clamp((std::max)(WorldToMapY(oz), WorldToMapY(oz + dz)) + 1, 0, mapH - 1);

	// 1軸ぶんのスラブ判定。線分が [lo,hi] にいる t の範囲で tEnter/tExit を狭める
	auto clipAxis = [](float origin, float delta, float lo, float hi, float& tEnter, float& tExit) {
		if (std::fabs(delta) < 1e-6f) {
			// この軸に動かない: 範囲内にいなければ交わらない
			return origin >= lo && origin <= hi;
		}
		float t1 = (lo - origin) / delta;
		float t2 = (hi - origin) / delta;
		if (t1 > t2) { std::swap(t1, t2); }
		tEnter = (std::max)(tEnter, t1);
		tExit = (std::min)(tExit, t2);
		return tEnter <= tExit;
		};

	float nearest = kNoHit;
	for (int y = minY; y <= maxY; ++y) {
		for (int x = minX; x <= maxX; ++x) {
			// 視線を遮るのは壁と、戦闘中のバリアだけ(床・穴・ゴールは見通せる)
			const Tile tile = map_[y][x];
			const bool blocks = tile == Tile::Wall || (tile == Tile::CombatWall && barrierActive);
			if (!blocks) { continue; }

			const float centerX = (x - mapW / 2) * tileSize_;
			const float centerZ = (y - mapH / 2) * tileSize_;
			const float half = tileSize_ * 0.5f;

			float tEnter = 0.0f;
			float tExit = 1.0f;
			if (clipAxis(ox, dx, centerX - half, centerX + half, tEnter, tExit) &&
				clipAxis(oz, dz, centerZ - half, centerZ + half, tEnter, tExit)) {
				nearest = (std::min)(nearest, tEnter);
			}
		}
	}
	return nearest;
}

bool MapCheck::FindPath(const Vector2& start, const Vector2& goal, float radius, bool canFly, std::vector<Vector2>& outPath) const {
	return PathFinder(map_, tileSize_, IsBarrierActive(roomState_)).FindPath(start, goal, radius, canFly, outPath);
}

bool MapCheck::CanWalkStraight(const Vector2& start, const Vector2& goal, float radius, bool canFly) const {
	return PathFinder(map_, tileSize_, IsBarrierActive(roomState_)).CanWalkStraight(start, goal, radius, canFly);
}

void MapCheck::SetRoomState(RoomState roomState) {
	if (roomState_ != roomState) {
		// 切り替わったとき
		if (roomState == RoomState::InCombat) {
			barrierAppierTimer_.Start(kBarrierAppierTime);
		} else if(roomState == RoomState::Cleared) {
			barrierDisappierTimer_.Start(kBarrierDisappierTime);
		}
	}

	roomState_ = roomState;
}

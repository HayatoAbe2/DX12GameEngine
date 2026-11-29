#include "PathFinder.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <queue>

namespace {
constexpr float kSqrt2 = 1.41421356f;
// MapCheck::ResolveCollision が穴の判定に使う、キャラ中心の大きさ(半分)
constexpr float kHoleHalfSize = 0.1f;
// ぴったり接しているだけなら当たりとしない
constexpr float kEpsilon = 1e-3f;
// 壁や穴から空けておく余白。ぎりぎりを通る経路だと、1フレームの移動(X→Yの順に動かす)や、
// 曲がり角の手前で曲がり始めることによるずれで接触して詰まる。そのずれより大きくしておく
constexpr float kClearanceMargin = 0.25f;
// 経路の最初の1本(いまの位置から先の点へ)に使う余白
constexpr float kStartMargin = 0.1f;
// 探す範囲(スタート・ゴールのタイルが通れないとき、何タイル先まで代わりを探すか)
constexpr int kNearestSearchRings = 3;

// 線分 a-b が、箱(boxMin, boxMax)の内側を通るか(接するだけは含まない)
bool SegmentCrossesBox(const Vector2& a, const Vector2& b, const Vector2& boxMin, const Vector2& boxMax) {
	const float origin[2] = { a.x, a.y };
	const float delta[2] = { b.x - a.x, b.y - a.y };
	const float lo[2] = { boxMin.x, boxMin.y };
	const float hi[2] = { boxMax.x, boxMax.y };

	float tEnter = 0.0f;
	float tExit = 1.0f;
	for (int i = 0; i < 2; ++i) {
		if (std::abs(delta[i]) < 1e-6f) {
			// この軸には動かない。範囲の外なら当たらない
			if (origin[i] <= lo[i] || origin[i] >= hi[i]) { return false; }
		} else {
			float t1 = (lo[i] - origin[i]) / delta[i];
			float t2 = (hi[i] - origin[i]) / delta[i];
			if (t1 > t2) { std::swap(t1, t2); }
			tEnter = (std::max)(tEnter, t1);
			tExit = (std::min)(tExit, t2);
			if (tEnter >= tExit) { return false; }
		}
	}
	return true;
}
}

PathFinder::PathFinder(const std::vector<std::vector<Tile>>& map, float tileSize, bool isBarrierActive)
	: map_(map), tileSize_(tileSize), isBarrierActive_(isBarrierActive) {
	height_ = static_cast<int>(map_.size());
	width_ = height_ > 0 ? static_cast<int>(map_[0].size()) : 0;
}

// 座標とタイルの変換は MapCheck::WorldToMapX / WorldToMapY と同じ
int PathFinder::ToCellX(float x) const {
	return static_cast<int>(std::floor(x / tileSize_ + 0.5f)) + width_ / 2;
}

int PathFinder::ToCellY(float y) const {
	return static_cast<int>(std::floor(y / tileSize_ + 0.5f)) + height_ / 2;
}

Vector2 PathFinder::ToWorld(int x, int y) const {
	return { (x - width_ / 2) * tileSize_, (y - height_ / 2) * tileSize_ };
}

bool PathFinder::IsSolid(int x, int y) const {
	if (x < 0 || y < 0 || x >= width_ || y >= height_) { return true; }

	switch (map_[y][x]) {
	case Tile::Wall:
	case Tile::Goal:
		return true;
	case Tile::CombatWall:
		return isBarrierActive_;
	default:
		return false;
	}
}

bool PathFinder::IsHole(int x, int y) const {
	if (x < 0 || y < 0 || x >= width_ || y >= height_) { return false; }
	return map_[y][x] == Tile::None;
}

int PathFinder::ClearanceCells(float radius) const {
	// 余白を含めた大きさが半タイル以内なら、中心に立つだけで隣に触れない(0枚)
	return (std::max)(0, static_cast<int>(std::ceil((radius + kClearanceMargin) / tileSize_ - 0.5f - 1e-4f)));
}

bool PathFinder::IsWalkable(int x, int y, int clearance, bool canFly) const {
	if (IsSolid(x, y)) { return false; }
	if (!canFly && IsHole(x, y)) { return false; }

	// 周りの壁に、キャラの大きさがかからないか
	for (int dy = -clearance; dy <= clearance; ++dy) {
		for (int dx = -clearance; dx <= clearance; ++dx) {
			if (IsSolid(x + dx, y + dy)) { return false; }
		}
	}
	return true;
}

bool PathFinder::FindNearestWalkable(const Vector2& pos, int clearance, float radius, bool canFly, bool requireClearHop, int& outX, int& outY) const {
	const int originX = ToCellX(pos.x);
	const int originY = ToCellY(pos.y);

	// 近い輪から順に探し、見つかった輪の中で一番近いものを選ぶ
	for (int ring = 0; ring <= kNearestSearchRings; ++ring) {
		bool found = false;
		float bestDistance = (std::numeric_limits<float>::max)();

		for (int dy = -ring; dy <= ring; ++dy) {
			for (int dx = -ring; dx <= ring; ++dx) {
				if ((std::max)(std::abs(dx), std::abs(dy)) != ring) { continue; }

				const int x = originX + dx;
				const int y = originY + dy;
				if (!IsWalkable(x, y, clearance, canFly)) { continue; }
				// いま立っている位置からそのタイルまで、余白なしでも当たらずに進めること
				if (requireClearHop && !IsClear(pos, ToWorld(x, y), radius, canFly, 0.0f)) { continue; }

				const Vector2 diff = ToWorld(x, y) - pos;
				const float distance = Dot(diff, diff);
				if (distance < bestDistance) {
					bestDistance = distance;
					outX = x;
					outY = y;
					found = true;
				}
			}
		}
		if (found) { return true; }
	}
	return false;
}

bool PathFinder::CanWalkStraight(const Vector2& start, const Vector2& goal, float radius, bool canFly) const {
	return IsClear(start, goal, radius, canFly, kClearanceMargin);
}

bool PathFinder::IsClear(const Vector2& start, const Vector2& goal, float radius, bool canFly, float margin) const {
	if (width_ <= 0 || height_ <= 0) { return false; }

	// 線分の周り(キャラの半径と余白ぶん広げた範囲)にあるタイルだけ調べる
	const float range = (std::max)(radius, kHoleHalfSize) + margin;
	const int minX = (std::max)(0, ToCellX((std::min)(start.x, goal.x) - range));
	const int maxX = (std::min)(width_ - 1, ToCellX((std::max)(start.x, goal.x) + range));
	const int minY = (std::max)(0, ToCellY((std::min)(start.y, goal.y) - range));
	const int maxY = (std::min)(height_ - 1, ToCellY((std::max)(start.y, goal.y) + range));

	for (int y = minY; y <= maxY; ++y) {
		for (int x = minX; x <= maxX; ++x) {
			// キャラは半径ぶんの四角として壁に当たる。穴は中心だけで判定される
			float expand = 0.0f;
			if (IsSolid(x, y)) {
				expand = radius + margin;
			} else if (!canFly && IsHole(x, y)) {
				expand = kHoleHalfSize + margin;
			} else {
				continue;
			}

			// 四角が線分に沿って動く範囲 = 線分と、広げたタイルの交差
			const Vector2 center = ToWorld(x, y);
			const float half = tileSize_ * 0.5f + (std::max)(expand - kEpsilon, 0.0f);
			if (SegmentCrossesBox(start, goal, { center.x - half, center.y - half }, { center.x + half, center.y + half })) {
				return false;
			}
		}
	}
	return true;
}

bool PathFinder::FindPath(const Vector2& start, const Vector2& goal, float radius, bool canFly, std::vector<Vector2>& outPath) const {
	outPath.clear();
	if (width_ <= 0 || height_ <= 0) { return false; }

	const int clearance = ClearanceCells(radius);

	// スタートとゴールのタイル(通れないタイルなら、近くの通れるタイル)
	// スタートは、いまの位置からそのタイルの中心へ直進できるものだけを選ぶ
	int startX = 0, startY = 0, goalX = 0, goalY = 0;
	if (!FindNearestWalkable(start, clearance, radius, canFly, true, startX, startY)) { return false; }
	if (!FindNearestWalkable(goal, clearance, radius, canFly, false, goalX, goalY)) { return false; }
	const bool isGoalInOwnCell = (goalX == ToCellX(goal.x) && goalY == ToCellY(goal.y));

	const int cellCount = width_ * height_;
	const int startIndex = startY * width_ + startX;
	const int goalIndex = goalY * width_ + goalX;

	std::vector<float> cost(cellCount, (std::numeric_limits<float>::max)());
	std::vector<int> parent(cellCount, -1);
	std::vector<char> closed(cellCount, 0);
	std::vector<signed char> walkableCache(cellCount, -1); // -1: 未判定

	auto isWalkable = [&](int x, int y) {
		if (x < 0 || y < 0 || x >= width_ || y >= height_) { return false; }
		signed char& cache = walkableCache[y * width_ + x];
		if (cache < 0) { cache = IsWalkable(x, y, clearance, canFly) ? 1 : 0; }
		return cache == 1;
	};

	// 8方向の移動に合うオクタイル距離
	auto heuristic = [&](int x, int y) {
		const float dx = static_cast<float>(std::abs(x - goalX));
		const float dy = static_cast<float>(std::abs(y - goalY));
		return (dx + dy) + (kSqrt2 - 2.0f) * (std::min)(dx, dy);
	};

	struct Entry {
		float priority;
		int index;
	};
	auto compare = [](const Entry& a, const Entry& b) { return a.priority > b.priority; };
	std::priority_queue<Entry, std::vector<Entry>, decltype(compare)> open(compare);

	static const int kDirections[8][2] = {
		{ 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 },
		{ 1, 1 }, { 1, -1 }, { -1, 1 }, { -1, -1 },
	};

	cost[startIndex] = 0.0f;
	open.push({ heuristic(startX, startY), startIndex });

	bool found = false;
	while (!open.empty()) {
		const Entry current = open.top();
		open.pop();

		if (closed[current.index]) { continue; }
		closed[current.index] = 1;

		if (current.index == goalIndex) {
			found = true;
			break;
		}

		const int cx = current.index % width_;
		const int cy = current.index / width_;
		for (const auto& dir : kDirections) {
			const int nx = cx + dir[0];
			const int ny = cy + dir[1];
			if (!isWalkable(nx, ny)) { continue; }

			// 斜め移動は、角をかすめないよう両隣も通れるときだけ
			const bool isDiagonal = dir[0] != 0 && dir[1] != 0;
			if (isDiagonal && (!isWalkable(cx + dir[0], cy) || !isWalkable(cx, cy + dir[1]))) { continue; }

			const int neighbor = ny * width_ + nx;
			if (closed[neighbor]) { continue; }

			const float newCost = cost[current.index] + (isDiagonal ? kSqrt2 : 1.0f);
			if (newCost < cost[neighbor]) {
				cost[neighbor] = newCost;
				parent[neighbor] = current.index;
				open.push({ newCost + heuristic(nx, ny), neighbor });
			}
		}
	}
	if (!found) { return false; }

	// ゴールからたどってスタートまでのタイルを集める(スタート→ゴールの順に直す)
	std::vector<int> cells;
	for (int index = goalIndex; index != -1; index = parent[index]) {
		cells.push_back(index);
	}
	std::reverse(cells.begin(), cells.end());

	// 実際のスタート位置 → 各タイルの中心 → (そこまで直進できるなら)実際の目標位置
	// 隣り合う点どうしは、スタート位置からの最初の1歩も含めて、進めることを確認済み
	std::vector<Vector2> points;
	points.push_back(start);
	for (int index : cells) {
		points.push_back(ToWorld(index % width_, index / width_));
	}
	if (isGoalInOwnCell && CanWalkStraight(points.back(), goal, radius, canFly)) {
		points.push_back(goal);
	}

	// 直進できる範囲で、できるだけ先の点へ飛ばして曲がり角だけ残す
	// 最初の1本(いまの位置から)だけは余白を小さくする。角を曲がり終えた直後のように壁の近くにいると、
	// 余白が足りず先の点へ飛ばせずに、いまいるタイルの中心(進行方向の後ろ側)へ戻る経路になってしまうため
	size_t anchor = 0;
	while (anchor + 1 < points.size()) {
		const float margin = (anchor == 0) ? kStartMargin : kClearanceMargin;
		size_t next = anchor + 1; // 隣の点へは必ず進める
		for (size_t i = points.size() - 1; i > anchor + 1; --i) {
			if (IsClear(points[anchor], points[i], radius, canFly, margin)) {
				next = i;
				break;
			}
		}
		outPath.push_back(points[next]);
		anchor = next;
	}
	return true;
}

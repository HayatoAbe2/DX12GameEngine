#include "FloorGenerator.h"
#include "RunRandom/RunRandom.h"
#include "Map/MapTile.h"
#include <algorithm>
#include <cmath>

Room* FloorGenerator::GenerateFloor(const FloorConfig& config) {
	// 最初の部屋
	Room first;
	first.type = RoomType::Start;
	first.startDirection = Direction::South;

	floor_ = first;
	return &floor_;
}

void FloorGenerator::EnsureNextRooms(Room& room, int depth, const FloorConfig& config) {
	const int nextDepth = depth + 1;
	if (nextDepth > config.bossDepth) {
		return; // ボス部屋(最後の部屋)の先は作らない
	}

	// 種類が決まっている階層(ボス・固定)は、同じ部屋が並ぶだけなので1部屋だけつなぐ
	const size_t count = config.IsFixedDepth(nextDepth) ? 1 : kBranchCount;
	while (room.nextRooms.size() < count) {
		Room next;

		// 部屋タイプ設定
		next.type = config.RoomTypeAt(nextDepth, room.type, RunRandom::Get().Float(RandomStream::Map, 0.0f, 1.0f));
		room.nextRooms.push_back(std::move(next));
	}
}

namespace {
	// 出口のバリアの group(シーンエディタの出口の道具が付ける名前と同じ)
	const char* ExitGroupKey(Direction direction) {
		switch (direction) {
		case Direction::North: return "north";
		case Direction::East:  return "east";
		case Direction::South: return "south";
		case Direction::West:  return "west";
		}
		return "";
	}

	constexpr float kExitBarrierDistance = 6.0f;	// group のない古い部屋データで、出口のバリアとみなす距離
}

void FloorGenerator::CloseExit(Direction direction, const Vector2& exitPosition) {
	auto& ctx = GameContext::GetInstance();
	auto& scene = ctx.Scene();
	BaseScene* current = scene.GetCurrentScene();

	// この出口に紐づいたバリア(シーンエディタの出口の道具で置いたもの)は、そのまま閉じたバリアにする
	// (バリアの大きさは MapCheck が戦闘の状態で 0~1マスに変えるので、大きさ0でも置いてあるバリア)
	const std::string key = ExitGroupKey(direction);
	bool found = false;
	for (InstancedModel* barrier : scene.FindInstancedModelsByTag("barrier")) {
		if (barrier->group != key) { continue; }
		barrier->tag = kClosedBarrierTag;
		found = true;
	}
	if (found) { return; }

	// 紐づけのない古い部屋データ: 出口の近くのバリアを、閉じたバリアのモデルへ移す
	for (InstancedModel* barrier : scene.FindInstancedModelsByTag("barrier")) {
		if (!barrier->group.empty()) { continue; }

		std::vector<Transform> closed;
		for (int i = barrier->GetNumInstance() - 1; i >= 0; --i) {
			const Transform t = barrier->GetTransforms()[i];
			if (Length(ToXZ(t.translate) - exitPosition) > kExitBarrierDistance) { continue; }
			closed.push_back(t);
			if (barrier->GetNumInstance() > 1) {
				barrier->RemoveInstance(i);
			} else {
				// 最後の1個ならオブジェクトごと閉じたバリアにする
				barrier->tag = kClosedBarrierTag;
				closed.pop_back();
				break;
			}
		}
		if (closed.empty()) { continue; }

		auto model = ctx.Asset().LoadInstancedModel(barrier->GetDirectoryPath(), barrier->name, 1);
		model->tag = kClosedBarrierTag;
		model->group = key;
		model->SetTransforms(0, closed[0]);
		for (size_t i = 1; i < closed.size(); ++i) { model->AddInstance(closed[i]); }
		current->AddObject(std::move(model));
	}
}

RoomType FloorGenerator::SelectRoomType() {
	float r = (RunRandom::Get().Float(RandomStream::Map, 0, 100));
	if (r < 80) {
		return RoomType::Combat;
	} else if (r < 15) {
		return RoomType::Elite;
	} else {
		return RoomType::Shop;
	}
}

int FloorGenerator::SelectRoomNumber(const Room& room, const FloorConfig& config) {
	if (room.type == RoomType::Combat) {
		const std::vector<int>& rooms = config.CombatRoomsOf(config.DifficultyOf(room.plan.difficulty).roomSize);
		if (!rooms.empty()) {
			return rooms[RunRandom::Get().Int(RandomStream::Map, 0, int(rooms.size()) - 1)];
		}
	}
	return RunRandom::Get().Int(RandomStream::Map, 1, int(roomNumberRange[int(room.type)]));
}

void FloorGenerator::LoadRoom(Room* room, Direction enterDir, std::vector<Room>& nextRooms, const FloorConfig& config, const std::vector<SideExit>& sideExits) {
	auto& ctx = GameContext::GetInstance();
	auto& scene = ctx.Scene();

	const int num = SelectRoomNumber(*room, config);
	std::string roomName;
	switch (room->type) {
	case RoomType::Start:
		roomName = "startRoom";
		break;

	case RoomType::Combat:
		roomName = "combatRoom";
		break;

	case RoomType::Elite:
	case RoomType::Boss:
		roomName = "bossRoom";
		break;

	case RoomType::Shop:
		roomName = "shopRoom";
		break;

	case RoomType::Event:
		roomName = "eventRoom";
		break;

	case RoomType::Goal:
		roomName = "goalRoom";
		break;

	case RoomType::Tutorial:
		roomName = "tutorialRoom";
		break;

	default:
		roomName = "combatRoom";
		break;
	}

	room->connector.clear();
	room->startDirection = GetOpposite(enterDir);
	room->startPos = {};

	// 部屋生成
	scene.SceneLoad("Resources/Debug/SceneEditor/" + roomName + std::to_string(num) + ".json");

	// 接続箇所を検索
	std::vector<Model*> models;
	for (auto& obj : scene.GetCurrentScene()->GetObjects()) {
		if (dynamic_cast<Model*>(obj)) {
			auto* model = dynamic_cast<Model*>(obj);
			models.push_back(model);
		}
	}

	// 次の部屋が1つだけ(種類が決まっている階層)なら、入ってきた方向の向かい側だけを出口にする
	const bool isSingleExit = nextRooms.size() == 1;
	const Direction frontDir = GetOpposite(room->startDirection);
	bool hasFrontConnector = false;
	for (auto& model : models) {
		auto it = exitDir.find(model->tag);
		if (it != exitDir.end() && it->second == frontDir) {
			hasFrontConnector = true;
			break;
		}
	}

	// 出口を作らなかった出入口(行き止まりにする)
	struct UnusedExit {
		Direction direction;
		Vector2 position;
	};
	std::vector<UnusedExit> unusedExits;

	// 次の部屋へつないだ出口の数(寄り道の出口は数えない)
	size_t exitCount = 0;

	// 出入口
	for (auto& model : models) {
		if (model->tag == "westConnector" ||
			model->tag == "eastConnector" ||
			model->tag == "southConnector" ||
			model->tag == "northConnector") {
			auto transform = model->GetTransform();

			// 出入口の方向
			Direction dir = Direction::North; // 初期値
			auto it = exitDir.find(model->tag);
			if (it != exitDir.end()) {
				dir = it->second;
			}

			if (dir == room->startDirection) {
				// スタート地点には出口を作らない
				room->startPos = ToXZ(transform.translate);
				continue;
			} else if (room->startPos.x == 0 && room->startPos.y == 0) {
				room->startPos = ToXZ(transform.translate);
			}

			// 寄り道の出口は、その部屋へつなぐ(次の部屋の数とは別)
			const auto sideExit = std::find_if(sideExits.begin(), sideExits.end(),
				[dir](const SideExit& exit) { return exit.direction == dir; });
			if (sideExit != sideExits.end()) {
				RoomConnector connector;
				connector.collider = { ToXZ(transform.translate - transform.scale * 0.5f), ToXZ(transform.translate + transform.scale * 0.5f) };
				connector.connectedRoom = sideExit->room;
				connector.direction = dir;
				room->connector.push_back(connector);
				continue;
			}

			// 向かい側以外には出口を作らない(部屋に向かい側の出入口がなければ、最初に見つかったものを使う)
			if (isSingleExit && hasFrontConnector && dir != frontDir) {
				unusedExits.push_back({ dir, ToXZ(transform.translate) });
				continue;
			}

			// 出入口を作成
			// 最後の部屋(ボス)は次の部屋がないので、出口は全てクリア用(つながる部屋なし)にする
			const bool isLastRoom = nextRooms.empty();
			if (isLastRoom || exitCount < nextRooms.size()) {
				RoomConnector connector;
				connector.collider = { ToXZ(transform.translate - transform.scale * 0.5f), ToXZ(transform.translate + transform.scale * 0.5f) };
				connector.connectedRoom = isLastRoom ? nullptr : &nextRooms[exitCount];
				connector.direction = dir;
				room->connector.push_back(connector);
				++exitCount;
			} else {
				unusedExits.push_back({ dir, ToXZ(transform.translate) });
			}
		}
	}

	// 使わない出口は、バリアを出したままにして行き止まりにする
	for (const UnusedExit& exit : unusedExits) {
		CloseExit(exit.direction, exit.position);
	}

	// タイル色を変える
	for (auto& floor : scene.FindInstancedModelsByTag("floor")) {
		for (int i = 0; i < floor->GetNumInstance(); ++i) {
			float r = ctx.RandomFloat(0.5f, 1.0f);
			floor->SetInstanceColor(i, { r,r,r,1 });
			// テクスチャを縦横に分けた区画のどれか1つを貼る(隣どうしで石の割れ方が変わる)
			const float cell = 1.0f / float(kFloorUVDivision);
			const Vector2 offset = {
				float(ctx.RandomInt(0, kFloorUVDivision - 1)) * cell,
				float(ctx.RandomInt(0, kFloorUVDivision - 1)) * cell };
			floor->SetInstanceUV(i, { cell, cell }, offset);
		}
	}
	for (auto& wall : scene.FindInstancedModelsByTag("wall")) {
		for (int i = 0; i < wall->GetNumInstance(); ++i) {
			float r = ctx.RandomFloat(0.8f, 1.0f);
			wall->SetInstanceColor(i, { r,r,r,1 });
		}
	}
}

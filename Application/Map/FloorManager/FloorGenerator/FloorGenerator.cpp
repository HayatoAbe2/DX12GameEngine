#include "FloorGenerator.h"
#include "RunRandom/RunRandom.h"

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

void FloorGenerator::LoadRoom(Room* room, Direction enterDir) {
	auto& ctx = GameContext::GetInstance();
	auto& scene = ctx.Scene();

	int num = RunRandom::Get().Int(RandomStream::Map, 1, int(roomNumberRange[int(room->type)]));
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
	const bool isSingleExit = room->nextRooms.size() == 1;
	const Direction frontDir = GetOpposite(room->startDirection);
	bool hasFrontConnector = false;
	for (auto& model : models) {
		auto it = exitDir.find(model->tag);
		if (it != exitDir.end() && it->second == frontDir) {
			hasFrontConnector = true;
			break;
		}
	}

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

			// 向かい側以外には出口を作らない(部屋に向かい側の出入口がなければ、最初に見つかったものを使う)
			if (isSingleExit && hasFrontConnector && dir != frontDir) {
				continue;
			}

			// 出入口を作成
			// 最後の部屋(ボス)は次の部屋がないので、出口は全てクリア用(つながる部屋なし)にする
			const bool isLastRoom = room->nextRooms.empty();
			if (isLastRoom || room->connector.size() < room->nextRooms.size()) {
				RoomConnector connector;
				connector.collider = { ToXZ(transform.translate - transform.scale * 0.5f), ToXZ(transform.translate + transform.scale * 0.5f) };
				connector.connectedRoom = isLastRoom ? nullptr : &room->nextRooms[room->connector.size()];
				connector.direction = dir;
				room->connector.push_back(connector);
			}
		}
	}

	// タイル色を変える
	for (auto& floor : scene.FindInstancedModelsByTag("floor")) {
		for (int i = 0; i < floor->GetNumInstance(); ++i) {
			float r = ctx.RandomFloat(0.5f, 1.0f);
			floor->SetInstanceColor(i, { r,r,r,1 });
		}
	}
	for (auto& wall : scene.FindInstancedModelsByTag("wall")) {
		for (int i = 0; i < wall->GetNumInstance(); ++i) {
			float r = ctx.RandomFloat(0.8f, 1.0f);
			wall->SetInstanceColor(i, { r,r,r,1 });
		}
	}
}
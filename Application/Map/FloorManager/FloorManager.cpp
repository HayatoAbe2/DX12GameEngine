#include "FloorManager.h"
#include "RandomSettings/RandomSettings.h"
#include "Objects/Character/Enemy/EnemyManager/EnemyManager.h"
#include "Data/FloorConfigSerializer.h"
#include "Data/RoomPlanSerializer.h"
#include "Data/JsonFormat.h"
#include <filesystem>
#include <fstream>

void FloorManager::Initialize() {
	// 設定ファイルを読み直す
	std::vector<DataIssue> issues;
	ReloadConfig(&issues);
	for (const auto& issue : issues) {
		OutputDebugStringA(((issue.isError ? "[FloorConfig error] " : "[FloorConfig warn] ") + issue.message + "\n").c_str());
	}

	maxDepth_ = config_.bossDepth; // 作る木に合わせて固定する
	currentDepth_ = 0;
	generator_ = std::make_unique<FloorGenerator>();
	currentRoom_ = generator_->GenerateFloor(config_);
	rootRoom_ = currentRoom_;
	generator_->EnsureNextRooms(*currentRoom_, currentDepth_, config_); // 次の部屋だけ作る(種類が決まっている階層は1つ、それ以外は3つ)

	// チュートリアル部屋(終了後開始部屋の次の部屋へ進む)
	tutorialRoom_ = Room{};
	tutorialRoom_.type = RoomType::Tutorial;

	LoadRoom(currentRoom_, Direction::North);
}

bool FloorManager::ReloadConfig(std::vector<DataIssue>* issues) {
	FloorConfig loaded;

	// ロード失敗
	if (!FloorConfigSerializer::Load(kFloorConfigPath, loaded)) {
		if (issues) { issues->push_back({ true, "FloorConfig.json を読めません" }); }
		return false;
	}

	bool ok = true;
	// エラー確認
	for (auto& issue : FloorConfigSerializer::Validate(loaded)) {
		if (issue.isError) { ok = false; }
		if (issues) { issues->push_back(std::move(issue)); }
	}
	if (!ok) { return false; }

	config_ = std::move(loaded);
	return true;
}

bool FloorManager::SaveFloorPlan(const std::string& path) const {
	if (!rootRoom_) { return false; }

	const std::filesystem::path p(path);
	std::error_code ec;
	if (p.has_parent_path()) { std::filesystem::create_directories(p.parent_path(), ec); }

	std::ofstream file(p);
	if (!file.is_open()) { return false; }
	file << DumpJson(RoomPlanSerializer::TreeToJson(*rootRoom_)) << '\n';
	return file.good();
}

bool FloorManager::LoadFloorPlan(const std::string& path, std::vector<DataIssue>* issues) {
	if (!rootRoom_) { return false; }

	std::ifstream file(path);
	if (!file.is_open()) { return false; } // ファイルがなければ何もしない

	// 例外を出さずに読む(壊れていれば discarded になる)
	const nlohmann::json j = nlohmann::json::parse(file, nullptr, false);
	if (j.is_discarded() || !j.is_object()) {
		if (issues) { issues->push_back({ true, "JSONとして読めません: " + path }); }
		return false;
	}

	RoomPlanSerializer::ApplyTree(*rootRoom_, j, maxDepth_, issues);
	return true;
}

void FloorManager::Update(EnemyManager* enemyManager, bool isRewardFinished) {
	switch (currentRoom_->state) {
	case RoomState::Entered:
		if (!enemyManager->GetEnemies().empty()) {
			// 敵が出現したら移行
			currentRoom_->state = RoomState::InCombat;
		} else if (currentRoom_->plan.enemies.empty()) {
			// 敵がいなかったらクリア扱い
			currentRoom_->state = RoomState::Cleared;
		}
		break;
	case RoomState::InCombat:
		if (enemyManager->GetEnemies().empty()) {
			// 敵がいなくなったら、宝箱の報酬待ちへ
			currentRoom_->state = RoomState::Rewarding;
		}
		break;
	case RoomState::Rewarding:
		if (isRewardFinished) {
			// 宝箱からアイテムが出たらクリア(バリアが消える)
			currentRoom_->state = RoomState::Cleared;
		}
		break;
	}
}

void FloorManager::LoadNextRoom(Direction enterDir) {
	for (auto& connector : currentRoom_->connector) {
		if (connector.direction == enterDir) {
			Room* next = connector.connectedRoom;
			if (!next) { return; } // 最後の部屋の出口(クリア)

			// チュートリアル部屋は階層を進めない(次の部屋は開始部屋のものを使うので、作らない)
			if (next->type == RoomType::Tutorial) {
				LoadRoom(next, enterDir);
				// ダミーの敵がいても戦闘にしない(バリア・戦闘の曲・報酬なし)
				next->state = RoomState::Cleared;
				currentRoom_ = next;
				return;
			}

			// 入る部屋の次の部屋を作る(出入口を作る LoadRoom より先)
			generator_->EnsureNextRooms(*next, currentDepth_ + 1, config_);
			LoadRoom(next, enterDir);

			// 現在の部屋を移動
			currentRoom_ = next;
			currentDepth_++;
			return;
		}
	}
}

std::vector<Room>& FloorManager::NextRoomsOf(Room& room) {
	// チュートリアル部屋は次の部屋を持たず、開始部屋の次の部屋へ進む
	return &room == &tutorialRoom_ ? rootRoom_->nextRooms : room.nextRooms;
}

void FloorManager::LoadRoom(Room* room, Direction enterDir) {
	// 開始部屋の横の出口は、チュートリアル部屋へつなぐ
	std::vector<SideExit> sideExits;
	if (room == rootRoom_) {
		sideExits.push_back({ kTutorialDirection, &tutorialRoom_ });
	}
	generator_->LoadRoom(room, enterDir, NextRoomsOf(*room), config_, sideExits);
}

Vector2 FloorManager::GetStartPos() {
	if (!currentRoom_) { return {}; }
	return currentRoom_->startPos;
}

std::vector<RoomConnector> FloorManager::GetConnector() {
	std::vector<RoomConnector> connectors;
	if (currentRoom_) {
		for (auto& c : currentRoom_->connector) {
			// 方向が違えば追加
			if (c.direction != currentRoom_->startDirection) {
				connectors.push_back(c);
			}
		}
	}

	return connectors;
}

void FloorManager::PlanNextRooms(RandomSettings* random) {
	if (!currentRoom_ || !random) { return; }

	const int childDepth = currentDepth_ + 1;
	for (auto& child : NextRoomsOf(*currentRoom_)) {
		if (child.plan.planned) { continue; } // 抽選済み、またはファイルで指定済み
		child.plan = random->PlanRoom(child.type, childDepth, config_);
	}
}
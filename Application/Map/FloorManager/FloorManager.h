#pragma once
#include "FloorGenerator/FloorGenerator.h"
#include "Map/FloorConfig.h"
#include "Data/DataIssue.h"
#include <string>
#include <vector>

class RandomSettings;
class EnemyManager;

/// <summary>
/// 部屋と進度管理
/// </summary>
class FloorManager {
public:
	void Initialize();
	// isRewardFinished: 敵全滅後の宝箱からアイテムが出たか(Rewarding→Clearedの条件)
	void Update(EnemyManager* enemyManager, bool isRewardFinished);

	void LoadNextRoom(Direction exitDir);
	Vector2 GetStartPos();

	int GetCurrentDepth() { return currentDepth_; }
	// 今フロアの最後(ボス)の階層
	int GetMaxDepth() const { return maxDepth_; }
	RoomType GetCurrentType() const { return currentRoom_ ? currentRoom_->type : RoomType::Start; }
	std::vector<RoomConnector> GetConnector();
	RoomState GetCurrentRoomState() { return currentRoom_->state; }

	// 部屋の内容生成
	void PlanNextRooms(RandomSettings* random);
	const RoomPlan& GetCurrentPlan() const {
		static const RoomPlan kEmpty;
		return currentRoom_ ? currentRoom_->plan : kEmpty;
	}

	// フロア設定を読み直す。エラーがあるときは今の設定のまま
	bool ReloadConfig(std::vector<DataIssue>* issues = nullptr);
	const FloorConfig& GetConfig() const { return config_; }

	// 部屋の予定をファイルへ出す・ファイルの内容を反映する(デバッグ用)
	bool SaveFloorPlan(const std::string& path) const;
	bool LoadFloorPlan(const std::string& path, std::vector<DataIssue>* issues = nullptr);
	const Room* GetRoot() const { return rootRoom_; }

private:
	// チュートリアル部屋へ行く、開始部屋の出口の方向
	static constexpr Direction kTutorialDirection = Direction::East;

	// 部屋の次の部屋(チュートリアル部屋は開始部屋の次の部屋)
	std::vector<Room>& NextRoomsOf(Room& room);
	// 部屋を読み込む(次の部屋と、開始部屋ならチュートリアル部屋への出口をつなぐ)
	void LoadRoom(Room* room, Direction enterDir);

	std::unique_ptr<FloorGenerator> generator_ = nullptr;
	Room* currentRoom_ = nullptr;
	Room* rootRoom_ = nullptr; // 最初の部屋(currentRoom_ は進んでいく)
	Room tutorialRoom_;        // チュートリアル部屋(開始部屋の横の出口からつながる。部屋の木には入れない)
	int currentDepth_ = 0;
	int maxDepth_ = 10;
	FloorConfig config_;
};


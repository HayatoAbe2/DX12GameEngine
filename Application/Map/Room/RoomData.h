#pragma once
#include "GameCommon.h"
#include "Rarity.h"

// 報酬(Heal は部屋の報酬だけ。敵からは落ちない)
enum class RewardType { None, Money, Weapon, Passive, Heal };

// 回復アイテム: 最大HPの何割を回復するか
constexpr float kHealRewardRate = 0.2f;

struct RewardPlan {
	RewardType type = RewardType::None;
	Rarity rarity = Rarity::Common;
	int amount = 0; // Money用
};

// 難易度(通常の戦闘部屋だけ)
constexpr int kNoDifficulty = 0;	// 難易度なし(戦闘部屋以外。基準の強さ)
constexpr int kMinDifficulty = 1;
constexpr int kMaxDifficulty = 5;
constexpr int kBaseDifficulty = 3;	// 敵データそのままの強さ

// 部屋の予定(入室前に確定)
struct RoomPlan {
	bool planned = false;
	std::vector<std::string> enemies; // 出現する敵の名前
	RewardPlan reward;
	int difficulty = kNoDifficulty; // 1〜5(通常の戦闘部屋だけ。それ以外は0)
};

// 部屋の状態
enum class RoomState {
	Entered,	// 入った直後
	InCombat,	// 戦闘中
	Rewarding,	// 敵を全滅させ、宝箱からアイテムが出るのを待っている(バリアは残る)
	Cleared		// 報酬が出た(バリアが消える)
};

// 戦闘用のバリアが張られている状態か
inline bool IsBarrierActive(RoomState state) {
	return state == RoomState::InCombat || state == RoomState::Rewarding;
}

// 部屋タイプ
enum class RoomType {
	Start,
	Combat,
	Elite,
	Boss,
	Shop,
	Event,
	Goal,
	Tutorial,	// 開始部屋の横の出口から入る練習部屋(階層は進まない。出口から1階へ進む)

	Count
};

// 方角
enum class Direction {
	North,
	East,
	South,
	West
};

struct Room;
// 出入口
struct RoomConnector {
	AABB2D collider;
	Direction direction;
	Room* connectedRoom = nullptr;
};

// 部屋構造体
struct Room {
	RoomType type;
	RoomPlan plan;
	RoomState state = RoomState::Entered;
	std::vector<Room> nextRooms;
	std::vector<RoomConnector> connector;
	Direction startDirection;
	Vector2 startPos;
};

// 寄り道の出口: 決まった方向の出口を、部屋の木に入っていない部屋へつなぐ(次の部屋の数には数えない)
struct SideExit {
	Direction direction;
	Room* room = nullptr;
};

// 抽選範囲の数(戦闘部屋は大きさごとに FloorConfig::combatRooms から選ぶので、ここの値は使わない)
constexpr unsigned int roomNumberRange[int(RoomType::Count)] = {1,1,1,1,1,1,1,1};
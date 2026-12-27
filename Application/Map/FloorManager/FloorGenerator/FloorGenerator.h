#pragma once
#include "GameCommon.h"
#include "Map/Room/RoomData.h"
#include "Map/FloorConfig.h"

/// <summary>
/// フロアをロードして生成
/// </summary>
class FloorGenerator {
public:
	/// <summary>
	/// フロア生成
	/// </summary>
	/// <returns>最初の部屋</returns>
	Room* GenerateFloor(const FloorConfig& config);

	/// <summary>
	/// 次の部屋を作る
	/// </summary>
	/// <param name="room">分岐前の部屋</param>
	/// <param name="depth">階層(最初の部屋は0)</param>
	void EnsureNextRooms(Room& room, int depth, const FloorConfig& config);

	/// <summary>
	/// 部屋の読み込み
	/// </summary>
	/// <param name="room">読み込む部屋</param>
	/// <param name="enterDir">入ってきた出口の方向</param>
	/// <param name="nextRooms">出口からつなぐ次の部屋(ふつうは room->nextRooms)</param>
	/// <param name="config">フロア設定(難易度に合う大きさの戦闘部屋を選ぶ)</param>
	/// <param name="sideExits">次の部屋とは別につなぐ寄り道の出口</param>
	void LoadRoom(Room* room, Direction enterDir, std::vector<Room>& nextRooms, const FloorConfig& config, const std::vector<SideExit>& sideExits = {});

	// 逆方向
	Direction GetOpposite(Direction direction) { return opposite.at(direction); }

private:
	static constexpr size_t kBranchCount = 3; // 種類が決まっていない階層でつなぐ部屋の数
	static constexpr int kFloorUVDivision = 2; // 床のテクスチャを縦横いくつに分けて、ブロックごとにどれかを貼るか

	// 使う部屋ファイルの番号を決める(戦闘部屋は、難易度に合う大きさのものから)
	int SelectRoomNumber(const Room& room, const FloorConfig& config);

	// 部屋タイプの決定
	RoomType SelectRoomType();

	// 使わない出口をふさぐ(道はそのままで、その出口のバリアを常に出ている閉じたバリアにする)
	void CloseExit(Direction direction, const Vector2& exitPosition);

	Room floor_;

	// 出口方向の割り当て
	std::unordered_map<std::string, Direction> exitDir{
		{ "westConnector", Direction::West },
		{ "eastConnector", Direction::East },
		{ "northConnector", Direction::North },
		{ "southConnector", Direction::South }
	};

	// 逆方向
	std::unordered_map<Direction, Direction> opposite{
		{ Direction::North, Direction::South },
		{ Direction::East, Direction::West },
		{ Direction::South, Direction::North },
		{ Direction::West, Direction::East }
	};
};


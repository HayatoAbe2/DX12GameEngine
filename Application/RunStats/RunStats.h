#pragma once
#include "Map/Room/RoomData.h"
#include <algorithm>
#include <vector>

/// <summary>
/// 1回の挑戦(ラン)の記録。リザルトとポーズメニューで表示する
/// GameScene の開始時に Reset し、各所から数を足す
/// </summary>
class RunStats {
public:
	static RunStats& Get() {
		static RunStats instance;
		return instance;
	}

	void Reset() { *this = RunStats(); }

	// 部屋に入った(depth: その部屋の深さ maxDepth: フロアの最大の深さ)
	void EnterRoom(RoomType type, int depth, int maxDepth) {
		route.push_back(type);
		deepest = (std::max)(deepest, depth);
		this->maxDepth = maxDepth;
	}

	int kills = 0;					// 倒した敵
	int moneyEarned = 0;			// 稼いだお金(最初の所持金は含まない)
	float playTime = 0.0f;			// プレイ時間(秒。ポーズ中は数えない)
	std::vector<RoomType> route;	// 通った部屋(順番)
	int deepest = 0;				// 到達した深さ
	int maxDepth = 0;				// フロアの最大の深さ
	bool isCleared = false;			// ボスを倒してクリアした
};

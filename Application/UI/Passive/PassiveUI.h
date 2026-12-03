#pragma once
#include "GameCommon.h"
#include "Timer/Timer.h"

class Player;

/// <summary>
/// 装備中のパッシブアイテム
/// </summary>
class PassiveUI {
public:
	PassiveUI(Player* player);

	void Draw();
	
private:
	// プレイヤー
	Player* player_ = nullptr;

	const Vector2 kDescriptionOffset = { 0,75 };

	// コントローラーのとき、説明を見る操作(十字キー左右)のアイコン
	std::unique_ptr<Sprite> dpadIcon_ = nullptr;
	const Vector2 kDpadIconSize = { 44,44 };
	const float kDpadIconGap = 64.0f; // 最後のアイテムの中心からアイコンの中心まで(右へ。左はお金の表示があるため)

	int select_ = 0;
	bool isSelectShow_ = false;
	Timer padSelectTimer_;
	float kPadSelectTime = 3.0f;
};


#pragma once
#include "Objects/Character/Player/PlayerActionState/PlayerActionState.h"
#include "Timer/Timer.h"
#include "GameCommon.h"

/// <summary>
/// 回避行動
/// </summary>
class PlayerDodge final : public PlayerActionState {
public:
	// 回避の時間・距離は PlayerTuning(調整値)の dodgeDuration / dodgeDistance
	PlayerDodge();
	bool Update(Player* player, MapCheck* mapCheck) override;
	PlayerState GetCurrentState() const override { return PlayerState::Dodge; }

private:
	Vector3 direction_{};
	float speed_ = 0.0f;
	Timer timer_;

	// 1フレームの移動を何回に分けて壁判定するか(速いので壁を抜けないように)
	static constexpr int kMoveSubSteps = 4;
};

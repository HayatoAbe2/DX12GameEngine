#pragma once
#include "Objects/Character/Player/PlayerActionState/PlayerActionState.h"
#include "Timer/Timer.h"
#include "GameCommon.h"

/// <summary>
/// 回避行動
/// </summary>
class PlayerDodge final : public PlayerActionState {
public:
	// 回避の時間(秒)。距離は kDistance のまま、時間を延ばして速度を落としている
	static constexpr float kDuration = 0.32f;
	static constexpr float kDistance = 3.75f; // 以前の 速度15 × 0.25秒 と同じ距離

	PlayerDodge();
	bool Update(Player* player, MapCheck* mapCheck) override;
	PlayerState GetCurrentState() const override { return PlayerState::Dodge; }

private:
	Vector3 direction_{};
	float speed_ = kDistance / kDuration;
	const float duration_ = kDuration;
	Timer timer_;
};

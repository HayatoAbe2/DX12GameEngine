#pragma once

/// <summary>
/// 凍結
/// </summary>
class FreezeStatus {
public:
	// 溜める(threshold: 発動に必要なスタック数、duration: 凍る時間(秒))。このとき凍ったら true
	bool AddStack(float amount, float threshold, float duration);
	// 時間を進める(decayDelay: 減り始めるまでの時間、decaySpeed: 1秒あたりに減る数)
	void Update(float dt, float decayDelay, float decaySpeed);
	// すべて消す
	void Clear();

	bool IsFrozen() const { return remainTime_ > 0.0f; }
	bool HasStack() const { return stack_ > 0.0f; }
	// スタックの溜まり具合(0~1)
	float GetStackRate() const;
	// 凍っている残り時間の割合(0~1)
	float GetRemainRate() const;
	// 凍ってからの時間(秒。演出用)
	float GetFrozenTime() const { return totalTime_ - remainTime_; }
	// 移動の速さの倍率(minRate: 凍る直前の倍率。凍っている間は0)
	float GetMoveSpeedRate(float minRate) const;

private:
	float stack_ = 0.0f;		// 溜まったスタック数
	float threshold_ = 1.0f;	// 発動に必要な数(最後に溜めたときの値)
	float idleTime_ = 0.0f;		// 最後に溜まってからの時間(秒)
	float remainTime_ = 0.0f;	// 凍っている残り時間(秒。0なら凍っていない)
	float totalTime_ = 0.0f;	// 凍る時間の合計(秒)
};

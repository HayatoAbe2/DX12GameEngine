#include "FreezeStatus.h"
#include <algorithm>

bool FreezeStatus::AddStack(float amount, float threshold, float duration) {
	// 凍っている間は溜まらない
	if (IsFrozen() || amount <= 0.0f || threshold <= 0.0f) { return false; }

	threshold_ = threshold;
	stack_ = (std::min)(stack_ + amount, threshold_);
	idleTime_ = 0.0f;
	if (stack_ < threshold_ || duration <= 0.0f) { return false; }

	// 発動: スタックを0に戻して凍る
	stack_ = 0.0f;
	totalTime_ = duration;
	remainTime_ = duration;
	return true;
}

void FreezeStatus::Update(float dt, float decayDelay, float decaySpeed) {
	if (IsFrozen()) {
		remainTime_ = (std::max)(remainTime_ - dt, 0.0f);
		return;
	}

	// しばらく溜まらないと減っていく
	if (stack_ > 0.0f) {
		idleTime_ += dt;
		if (idleTime_ >= decayDelay) {
			stack_ = (std::max)(stack_ - decaySpeed * dt, 0.0f);
		}
	}
}

void FreezeStatus::Clear() {
	stack_ = 0.0f;
	idleTime_ = 0.0f;
	remainTime_ = 0.0f;
}

float FreezeStatus::GetStackRate() const {
	return std::clamp(stack_ / threshold_, 0.0f, 1.0f);
}

float FreezeStatus::GetRemainRate() const {
	return totalTime_ > 0.0f ? std::clamp(remainTime_ / totalTime_, 0.0f, 1.0f) : 0.0f;
}

float FreezeStatus::GetMoveSpeedRate(float minRate) const {
	if (IsFrozen()) { return 0.0f; }
	return 1.0f + (std::clamp(minRate, 0.0f, 1.0f) - 1.0f) * GetStackRate();
}

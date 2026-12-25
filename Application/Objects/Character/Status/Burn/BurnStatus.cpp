#include "BurnStatus.h"
#include <algorithm>
#include <cmath>

bool BurnStatus::AddStack(float amount, float threshold, const BurnParam& param) {
	// 燃えている間は溜まらない
	if (IsBurning() || amount <= 0.0f || threshold <= 0.0f) { return false; }

	threshold_ = threshold;
	stack_ += amount;
	idleTime_ = 0.0f;
	if (stack_ < threshold_) { return false; }

	// 発動: ゲージを0に戻して燃え始める
	stack_ = 0.0f;
	param_ = param;
	param_.interval = (std::max)(param_.interval, kMinInterval);
	ticksLeft_ = (std::max)(int(std::round(param_.duration / param_.interval)), 1);
	totalTime_ = param_.interval * float(ticksLeft_);
	remainTime_ = totalTime_;
	tickTimer_ = 0.0f;
	ignitedTime_ = 0.0f;
	return true;
}

float BurnStatus::Update(float dt, float decayDelay, float decaySpeed) {
	ignitedTime_ += dt;

	if (!IsBurning()) {
		// しばらく溜まらないと減っていく
		if (stack_ > 0.0f) {
			idleTime_ += dt;
			if (idleTime_ >= decayDelay) {
				stack_ = (std::max)(stack_ - decaySpeed * dt, 0.0f);
			}
		}
		return 0.0f;
	}

	remainTime_ = (std::max)(remainTime_ - dt, 0.0f);
	tickTimer_ += dt;
	float damage = 0.0f;
	while (tickTimer_ >= param_.interval && ticksLeft_ > 0) {
		tickTimer_ -= param_.interval;
		ticksLeft_--;
		damage += param_.damage;
	}
	return damage;
}

void BurnStatus::Clear() {
	stack_ = 0.0f;
	idleTime_ = 0.0f;
	ticksLeft_ = 0;
	tickTimer_ = 0.0f;
	remainTime_ = 0.0f;
}

float BurnStatus::GetStackRate() const {
	return std::clamp(stack_ / threshold_, 0.0f, 1.0f);
}

float BurnStatus::GetRemainRate() const {
	return totalTime_ > 0.0f ? std::clamp(remainTime_ / totalTime_, 0.0f, 1.0f) : 0.0f;
}

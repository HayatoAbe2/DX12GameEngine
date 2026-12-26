#include "BulletChangeRunner.h"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace {
	constexpr float kDegToRad = std::numbers::pi_v<float> / 180.0f;

	// 左回りに回す
	Vector2 Rotate(const Vector2& v, float angle) {
		const float c = std::cos(angle);
		const float s = std::sin(angle);
		return { v.x * c - v.y * s, v.x * s + v.y * c };
	}
}

float BulletChangeRunner::Gradual::Take(float deltaTime) {
	const float step = deltaTime < time ? amount * deltaTime / time : amount;
	amount -= step;
	time = (std::max)(time - deltaTime, 0.0f);
	return step;
}

void BulletChangeRunner::Start(const std::vector<BulletChange>& changes, const Vector2& direction) {
	changes_ = changes;
	std::stable_sort(changes_.begin(), changes_.end(), [](const BulletChange& a, const BulletChange& b) { return a.time < b.time; });
	next_ = 0;
	time_ = 0.0f;
	direction_ = direction;
	speedChange_ = {};
	turn_ = {};
}

const SplitChange* BulletChangeRunner::Update(float deltaTime, const Vector2& position, const std::optional<Vector2>& target, Vector2& velocity) {
	if (changes_.empty()) { return nullptr; }

	// 加速・跳弾で変わった速度を受け取る
	speed_ = Length(velocity);
	if (speed_ > kMinMoveSpeed) { direction_ = velocity / speed_; }

	// 時間が来た変化を始める。分裂したら、残りは分かれた弾が続ける
	time_ += deltaTime;
	const SplitChange* split = nullptr;
	while (!split && next_ < changes_.size() && changes_[next_].time <= time_) {
		std::visit([&](const auto& change) {
			using Change = std::decay_t<decltype(change)>;
			if constexpr (std::is_same_v<Change, SplitChange>) {
				split = &change;
			} else if constexpr (std::is_same_v<Change, AimChange>) {
				Begin(change, position, target);
			} else {
				Begin(change);
			}
			}, changes_[next_].action);
		++next_;
	}

	if (split) {
		// 分かれた弾は新しい向きと速さで始まるので、途中の加減速と曲がりは引き継がない
		speedChange_ = {};
		turn_ = {};
		return split;
	}

	speed_ = (std::max)(speed_ + speedChange_.Take(deltaTime), 0.0f);
	const float angle = turn_.Take(deltaTime);
	if (angle != 0.0f) { direction_ = Rotate(direction_, angle); }
	velocity = direction_ * speed_;
	return nullptr;
}

void BulletChangeRunner::Begin(const SpeedChange& change) {
	speedChange_ = { change.speed - speed_, change.duration };
}

void BulletChangeRunner::Begin(const TurnChange& change) {
	// すぐ曲がるときはここで回す(同じ時間に分裂しても、曲がった向きから分かれるように)
	if (change.duration <= 0.0f) {
		direction_ = Rotate(direction_, change.angle * kDegToRad);
		turn_ = {};
		return;
	}
	turn_ = { change.angle * kDegToRad, change.duration };
}

void BulletChangeRunner::Begin(const AimChange& change, const Vector2& position, const std::optional<Vector2>& target) {
	turn_ = {};
	if (!target) { return; }
	const Vector2 toTarget = *target - position;
	if (Length(toTarget) <= kMinMoveSpeed) { return; } // 相手と重なっている
	direction_ = Rotate(Normalize(toTarget), change.angle * kDegToRad);
}

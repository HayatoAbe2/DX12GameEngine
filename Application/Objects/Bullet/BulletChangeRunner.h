#pragma once
#include "GameCommon.h"
#include "Objects/Bullet/BulletChange.h"
#include <optional>
#include <vector>

/// <summary>
/// 弾1発分の途中変化を進める。時間が来た変化を始めて、弾の速度を書き換える
/// </summary>
class BulletChangeRunner {
public:
	// direction: 撃った向き
	void Start(const std::vector<BulletChange>& changes, const Vector2& direction);

	// target: 狙う相手の位置(いなければ向きを変えない)
	// 分裂する時間が来たら、その設定を返す(分裂させるのは呼び出し側。続きは分かれた弾へコピーして引き継ぐ)
	const SplitChange* Update(float deltaTime, const Vector2& position, const std::optional<Vector2>& target, Vector2& velocity);

	// 進む向き(止まっていても、最後に向いていた方を返す)
	const Vector2& GetDirection() const { return direction_; }

private:
	// 時間をかけて足していく値(残りの量と時間)
	struct Gradual {
		float amount = 0.0f;
		float time = 0.0f;

		// 今回足す量を取り出す
		float Take(float deltaTime);
	};

	// 変化を始める(種類ごと)
	void Begin(const SpeedChange& change);
	void Begin(const TurnChange& change);
	void Begin(const AimChange& change, const Vector2& position, const std::optional<Vector2>& target);

	std::vector<BulletChange> changes_;	// 時間の早い順
	size_t next_ = 0;					// 次に始める変化
	float time_ = 0.0f;					// 撃ってからの時間(秒)

	Vector2 direction_{ 1.0f, 0.0f };
	float speed_ = 0.0f;
	Gradual speedChange_;	// 途中の加減速
	Gradual turn_;			// 途中の曲がり(ラジアン)

	static constexpr float kMinMoveSpeed = 0.0001f;	// これより遅ければ止まっているとみなす
};

#pragma once

/// <summary>
/// ヒットストップ(攻撃が当たった瞬間にゲームを少しだけ止める)
/// どこからでも Request で止められる。GameScene が Update で止まっているか確認する
/// </summary>
class HitStop {
public:
	// seconds 秒止める(すでに止まっているときは長い方)
	static void Request(float seconds);
	// 時間を進める。止まっている間は true
	static bool Update(float deltaTime);
	// 止まっているか
	static bool IsStopping() { return remaining_ > 0.0f; }
	// 解除(シーン開始時など)
	static void Clear() { remaining_ = 0.0f; }

	// ---- 止める長さ(秒) ----
	static constexpr float kEnemyKill = 0.06f;	// 敵を倒した
	static constexpr float kPlayerHit = 0.08f;	// プレイヤーが被弾した

private:
	static inline float remaining_ = 0.0f;
};

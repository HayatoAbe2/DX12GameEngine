#pragma once
#include "GameCommon.h"

/// <summary>
/// チャージ中の弾の表示
/// </summary>
class ChargeEffect final {
public:
	ChargeEffect(Vector4 color);

	// center: 弾の中心(発射位置) / radius: 発射される弾の半径 / rate: 溜め具合(0〜1)
	void Update(const Vector3& center, float radius, float rate);
	void Draw();

private:
	// パーティクル
	std::unique_ptr<ParticleSystem> particle_;
	Vector4 color_ = { 1,1,1,1 };
	const int kParticleCount_ = 200;
	static constexpr int kCoreLifeTime = 3;			// 中心の玉の寿命(フレーム)
	static constexpr int kGatherLifeTime = 10;		// 集まる粒の寿命(フレーム)
	static constexpr int kGatherPerFrame = 6;		// 1フレームに出す集まる粒の数
	static constexpr float kGatherDistance = 1.2f;	// 集まる粒を出す距離(弾の半径の外側)
	static constexpr float kGatherSize = 0.12f;		// 集まる粒の大きさ
	static constexpr float kMinCoreSize = 0.35f;	// 溜め始めでも見える、中心の玉の最小の大きさ
};


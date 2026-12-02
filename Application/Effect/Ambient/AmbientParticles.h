#pragma once
#include "GameCommon.h"

/// <summary>
/// 空気中を漂う光の粒(ダンジョンの雰囲気づくり)
/// プレイヤーの周りに少しずつ出して、ゆっくり漂わせる
/// </summary>
class AmbientParticles final {
public:
	AmbientParticles();
	// center: 出す範囲の中心(プレイヤー)
	void Update(const Vector3& center);
	void Draw();

private:
	std::unique_ptr<ParticleSystem> particle_;
	int emitTimer_ = 0;

	static constexpr int kParticleNum = 160;
	static constexpr int kEmitInterval = 2;			// 何フレームごとに1粒出すか
	static constexpr float kRangeX = 16.0f;			// 出す範囲(中心から左右)
	static constexpr float kRangeZ = 12.0f;			// 出す範囲(中心から前後)
	static constexpr float kMinHeight = 0.3f;
	static constexpr float kMaxHeight = 3.5f;
	static constexpr int kMinLifeTime = 180;
	static constexpr int kMaxLifeTime = 300;
	static constexpr int kFadeIn = 40;				// 出てから濃くなるまでのフレーム数
	static constexpr Vector4 kColorA = { 0.35f, 0.55f, 1.0f, 0.7f };	// 青
	static constexpr Vector4 kColorB = { 0.7f, 0.4f, 1.0f, 0.7f };		// 紫
};

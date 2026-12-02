#pragma once
#include "GameCommon.h"

/// <summary>
/// 敵の撃破エフェクト
/// 光が弾けて破片が飛び散り、魂のような光がふわっと昇っていく
/// </summary>
class DeathEffect final {
public:
	// pos: 敵の足元 size: 大きさの倍率(敵の大きさに合わせる)
	DeathEffect(const Vector3& pos, float size, const Vector4& color);
	void Update();
	void Draw();

	bool IsFinished() const { return frame_ >= kDuration; }

private:
	std::unique_ptr<ParticleSystem> particle_;
	int frame_ = 0;

	static constexpr int kParticleNum = 64;
	static constexpr int kDuration = 80;		// 全部消えるまでのフレーム数
	static constexpr int kBurstCount = 26;		// 飛び散る破片
	static constexpr int kSoulCount = 10;		// 昇っていく光
	static constexpr float kCenterHeight = 0.7f;	// 弾ける中心の高さ(足元から)
};

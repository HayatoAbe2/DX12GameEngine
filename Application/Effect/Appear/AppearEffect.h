#pragma once
#include "GameCommon.h"

/// <summary>
/// 敵の出現エフェクト
/// 足元に光の輪が広がり、輪から光の粒が昇る。中心には光の柱
/// </summary>
class AppearEffect final {
public:
	// pos: 出現位置(足元) size: 大きさの倍率 duration: 出現にかかる時間(秒)
	AppearEffect(const Vector3& pos, float size, float duration, const Vector4& color);
	void Update();
	void Draw();

	bool IsFinished() const { return time_ >= duration_ + kFadeOutTime + kParticleTail; }

private:
	std::unique_ptr<Primitive> ring_;
	std::unique_ptr<ParticleSystem> particle_;

	Vector3 pos_{};
	float size_ = 1.0f;
	float duration_ = 0.7f;
	Vector4 color_{};
	float time_ = 0.0f;

	static constexpr float kRingRadius = 1.1f;		// 輪の半径(size倍)
	static constexpr float kExpandTime = 0.25f;		// 輪が広がりきるまで(秒)
	static constexpr float kFadeOutTime = 0.35f;	// 出現後に消えるまで(秒)
	static constexpr float kParticleTail = 0.6f;	// 最後の粒が消えるまで(秒)
	static constexpr int kParticleNum = 96;
	static constexpr int kEmitPerFrame = 2;			// 輪から昇る粒(1フレームあたり)
};

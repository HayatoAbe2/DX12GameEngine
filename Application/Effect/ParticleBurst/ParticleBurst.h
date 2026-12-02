#pragma once
#include "GameCommon.h"

/// <summary>
/// 一度に出して、全部消えたら終わるパーティクル(飛び散り・きらめきなど)
/// 作ってから Emit で粒を出し、EffectManager が更新・描画・削除する
/// </summary>
class ParticleBurst final {
public:
	// capacity: 最大の粒数 duration: 終わるまでのフレーム数(最も長い粒の寿命以上にする)
	ParticleBurst(int capacity, int duration);

	void Emit(const ParticleEmitParam& param) { particle_->Emit(param); }
	void Update();
	void Draw();

	bool IsFinished() const { return frame_ >= duration_; }

private:
	std::unique_ptr<ParticleSystem> particle_;
	int duration_ = 0;
	int frame_ = 0;
};

#pragma once
#include "GameCommon.h"
#include <memory>
#include <vector>

/// <summary>
/// 全部の弾で共有する光の粒(弾本体・尾・飛び散り)
/// 弾ごとに持たず1か所にまとめることで、弾が多くても描画の回数が増えないようにする
/// </summary>
class BulletParticles final {
public:
	BulletParticles();

	void Emit(const ParticleEmitParam& param);
	void Update();
	void Draw();
	// 出ている粒を全部消す
	void Clear();

private:
	void AddSystem();

	// いっぱいになったら1つ足す(弾が見えなくならないように)
	std::vector<std::unique_ptr<ParticleSystem>> systems_;
	static constexpr int kSystemParticleNum = 4096;	// 1つに入る粒の数
};

#include "ChargeEffect.h"
#include <algorithm>
#include <cmath>

ChargeEffect::ChargeEffect(Vector4 color) {
	auto& ctx = GameContext::GetInstance();
	auto& asset = ctx.Asset();

	// パーティクル
	particle_ = asset.CreateParticleSystem(asset.CreateMaterial(asset.LoadTexture("Resources/Particle/Fire/circle.png")), kParticleCount_);
	particle_->SetLifeTime(kGatherLifeTime);
	particle_->SetColor(color);
	color_ = color;
}

void ChargeEffect::Update(const Vector3& center, float radius, float rate) {
	auto& ctx = GameContext::GetInstance();
	const float pi2 = std::numbers::pi_v<float> * 2.0f;

	// 中心の玉(発射される弾の大きさ。溜め始めでも少し見える。少し揺らす)
	{
		float size = (std::max)(radius * 2.0f, kMinCoreSize) * ctx.RandomFloat(0.9f, 1.1f);
		ParticleEmitParam p;
		p.transform = { Vector3{ size, size, size }, {}, center };
		p.color = color_;
		p.lifeTime = kCoreLifeTime;
		particle_->Emit(p);
	}

	// 周りから集まってくる粒(溜まるほど多く、速く)
	const int count = 1 + int(float(kGatherPerFrame) * (0.3f + 0.7f * rate));
	for (int i = 0; i < count; ++i) {
		// 球の表面のランダムな方向
		float yaw = ctx.RandomFloat(0.0f, pi2);
		float y = ctx.RandomFloat(-0.6f, 0.6f);
		float r = std::sqrt((std::max)(1.0f - y * y, 0.0f));
		Vector3 dir = { std::cos(yaw) * r, y, std::sin(yaw) * r };

		float distance = radius + kGatherDistance * ctx.RandomFloat(0.7f, 1.0f);
		Vector3 offset = dir * distance;
		// 寿命のうちに中心(弾の表面)まで届く速さ(1フレームあたり)
		Vector3 velocity = -dir * ((distance - radius) / float(kGatherLifeTime));

		float s = kGatherSize * ctx.RandomFloat(0.7f, 1.3f);
		ParticleEmitParam p;
		p.transform = { Vector3{ s, s, s }, {}, center + offset };
		p.velocity = velocity;
		p.color = color_;
		p.lifeTime = kGatherLifeTime;
		p.endScale = 0.5f;
		p.fadeIn = 3;
		particle_->Emit(p);
	}
	particle_->Update();
}

void ChargeEffect::Draw() {
	auto& ctx = GameContext::GetInstance();
	auto& render = ctx.Render();

	// パーティクル
	render.DrawParticle(particle_.get(), BlendMode::Add);
}

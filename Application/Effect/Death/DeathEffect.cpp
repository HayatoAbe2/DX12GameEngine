#include "DeathEffect.h"
#include <cmath>
#include <numbers>

namespace {
	// 1フレームあたりの時間(パーティクルはフレーム単位で動く)
	constexpr float kFrameTime = 1.0f / 60.0f;

	Vector4 MixWhite(const Vector4& color, float t) {
		return {
			color.x + (1.0f - color.x) * t,
			color.y + (1.0f - color.y) * t,
			color.z + (1.0f - color.z) * t,
			color.w
		};
	}
}

DeathEffect::DeathEffect(const Vector3& pos, float size, const Vector4& color) {
	auto& ctx = GameContext::GetInstance();
	auto& asset = ctx.Asset();

	particle_ = asset.CreateParticleSystem(asset.CreateMaterial(asset.LoadTexture("Resources/Particle/Fire/circle.png")), kParticleNum);
	particle_->SetLifeTime(kDuration);
	particle_->SetColor({ 1,1,1,1 });

	const Vector3 center = pos + Vector3{ 0.0f, kCenterHeight * size, 0.0f };
	const float pi2 = std::numbers::pi_v<float> * 2.0f;

	// ---- 弾ける光(白い芯 + 色の広がり) ----
	{
		ParticleEmitParam p;
		float s = 2.5f * size;
		p.transform = { Vector3{ s, s, s }, {}, center };
		p.color = MixWhite(color, 0.8f);
		p.lifeTime = 8;
		p.endScale = 1.8f;
		particle_->Emit(p);

		s = 4.0f * size;
		p.transform = { Vector3{ s, s, s }, {}, center };
		p.color = { color.x, color.y, color.z, 0.7f };
		p.lifeTime = 14;
		p.endScale = 2.0f;
		particle_->Emit(p);
	}

	// ---- 飛び散る破片(上向きに広がって、重力で落ちる) ----
	for (int i = 0; i < kBurstCount; ++i) {
		float angle = ctx.RandomFloat(0.0f, pi2);
		float horizontal = ctx.RandomFloat(3.0f, 9.0f) * size;
		float up = ctx.RandomFloat(2.0f, 7.0f) * size;

		ParticleEmitParam p;
		float s = ctx.RandomFloat(0.3f, 0.65f) * size;
		p.transform = { Vector3{ s, s, s }, {}, center };
		p.velocity = Vector3{ std::cos(angle) * horizontal, up, std::sin(angle) * horizontal } * kFrameTime;
		p.acceleration = { 0.0f, -14.0f * kFrameTime * kFrameTime, 0.0f };
		p.drag = 0.9f;
		p.color = MixWhite(color, ctx.RandomFloat(0.0f, 0.5f));
		p.lifeTime = ctx.RandomInt(22, 40);
		p.endScale = 0.0f;
		particle_->Emit(p);
	}

	// ---- 昇っていく光 ----
	for (int i = 0; i < kSoulCount; ++i) {
		float angle = ctx.RandomFloat(0.0f, pi2);
		float dist = ctx.RandomFloat(0.0f, 0.6f) * size;

		ParticleEmitParam p;
		float s = ctx.RandomFloat(0.25f, 0.45f) * size;
		p.transform = { Vector3{ s, s, s }, {}, pos + Vector3{ std::cos(angle) * dist, ctx.RandomFloat(0.1f, 0.6f) * size, std::sin(angle) * dist } };
		p.velocity = Vector3{ 0.0f, ctx.RandomFloat(1.5f, 3.0f), 0.0f } * kFrameTime;
		p.acceleration = { 0.0f, 0.6f * kFrameTime * kFrameTime, 0.0f };
		p.drag = 0.98f;
		p.color = MixWhite(color, 0.4f);
		p.lifeTime = ctx.RandomInt(45, kDuration - 5);
		p.endScale = 0.0f;
		particle_->Emit(p);
	}
}

void DeathEffect::Update() {
	particle_->Update();
	++frame_;
}

void DeathEffect::Draw() {
	auto& render = GameContext::GetInstance().Render();
	render.DrawParticle(particle_.get(), BlendMode::Add);
}

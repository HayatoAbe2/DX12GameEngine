#include "AppearEffect.h"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace {
	constexpr float kFrameTime = 1.0f / 60.0f;
}

AppearEffect::AppearEffect(const Vector3& pos, float size, float duration, const Vector4& color)
	: pos_(pos), size_(size), duration_(duration), color_(color) {
	auto& asset = GameContext::GetInstance().Asset();

	// 足元の輪
	ring_ = asset.CreatePrimitive(asset.CreateMaterial(asset.LoadTexture("Resources/Debug/gradationLine.png")), PrimitiveShape::Ring);
	ring_->transform_.rotate.x = std::numbers::pi_v<float> / 2.0f;
	ring_->transform_.translate = { pos.x, 0.06f, pos.z };
	ring_->transform_.scale = { 0.0f, 0.0f, 1.0f };
	MaterialData data = ring_->GetMaterial()->GetData();
	data.enableLighting = false;
	data.color = color;
	ring_->GetMaterial()->SetData(data);

	// 光の粒
	particle_ = asset.CreateParticleSystem(asset.CreateMaterial(asset.LoadTexture("Resources/Particle/Fire/circle.png")), kParticleNum);
	particle_->SetLifeTime(30);
	particle_->SetColor({ 1,1,1,1 });
}

void AppearEffect::Update() {
	auto& ctx = GameContext::GetInstance();
	time_ += ctx.GetDeltatime();
	particle_->Update();

	// ---- 輪(広がって回り、出現後に消える) ----
	float expand = std::clamp(time_ / kExpandTime, 0.0f, 1.0f);
	expand = 1.0f - (1.0f - expand) * (1.0f - expand) * (1.0f - expand); // EaseOutCubic
	float radius = kRingRadius * size_ * expand;
	ring_->transform_.scale = { radius, radius, 1.0f };
	ring_->transform_.rotate.y += 2.0f * ctx.GetDeltatime();

	float alpha = 1.0f;
	if (time_ > duration_) {
		alpha = 1.0f - std::clamp((time_ - duration_) / kFadeOutTime, 0.0f, 1.0f);
	}
	MaterialData data = ring_->GetMaterial()->GetData();
	data.color = { color_.x, color_.y, color_.z, color_.w * alpha };
	ring_->GetMaterial()->SetData(data);

	// ---- 粒(出現している間だけ出す) ----
	if (time_ < duration_) {
		const float pi2 = std::numbers::pi_v<float> * 2.0f;
		for (int i = 0; i < kEmitPerFrame; ++i) {
			float angle = ctx.RandomFloat(0.0f, pi2);
			ParticleEmitParam p;
			float s = ctx.RandomFloat(0.15f, 0.3f) * size_;
			p.transform = { Vector3{ s, s, s }, {}, pos_ + Vector3{ std::cos(angle) * radius, 0.1f, std::sin(angle) * radius } };
			p.velocity = Vector3{ 0.0f, ctx.RandomFloat(2.0f, 4.0f) * size_, 0.0f } * kFrameTime;
			p.drag = 0.97f;
			p.color = { color_.x * 0.6f + 0.4f, color_.y * 0.6f + 0.4f, color_.z * 0.6f + 0.4f, 1.0f };
			p.lifeTime = ctx.RandomInt(22, 34);
			p.endScale = 0.0f;
			particle_->Emit(p);
		}

		// 中心の光の柱(縦長の光を毎フレーム出し直す)
		float pillar = std::sin(std::clamp(time_ / duration_, 0.0f, 1.0f) * std::numbers::pi_v<float>);
		ParticleEmitParam p;
		p.transform = { Vector3{ 1.6f * size_, 4.0f * size_, 1.0f }, {}, pos_ + Vector3{ 0.0f, 1.5f * size_, 0.0f } };
		p.color = { color_.x, color_.y, color_.z, 0.6f * pillar };
		p.lifeTime = 1;
		particle_->Emit(p);
	}
}

void AppearEffect::Draw() {
	auto& render = GameContext::GetInstance().Render();
	render.DrawPrimitive(ring_.get(), BlendMode::Add);
	render.DrawParticle(particle_.get(), BlendMode::Add);
}

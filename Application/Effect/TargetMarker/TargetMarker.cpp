#include "TargetMarker.h"
#include <algorithm>
#include <cmath>
#include <numbers>

TargetMarker::TargetMarker() {
	auto& asset = GameContext::GetInstance().Asset();
	auto create = [&]() {
		auto p = asset.CreatePrimitive(asset.CreateMaterial(asset.LoadTexture("Resources/Debug/gradationLine.png")), PrimitiveShape::Ring);
		p->transform_.rotate.x = std::numbers::pi_v<float> / 2.0f;
		p->transform_.scale = { 0.001f, 0.001f, 1.0f };
		MaterialData data = p->GetMaterial()->GetData();
		data.enableLighting = false;
		data.color = { kColor.x, kColor.y, kColor.z, 0.0f };
		p->GetMaterial()->SetData(data);
		return p;
		};
	ring_ = create();
	pulse_ = create();
}

void TargetMarker::SetAlpha(Primitive* primitive, float alpha) {
	MaterialData data = primitive->GetMaterial()->GetData();
	data.color = { kColor.x, kColor.y, kColor.z, kColor.w * alpha };
	primitive->GetMaterial()->SetData(data);
}

void TargetMarker::Update(bool hasTarget, const Vector3& pos, float radius, bool changed) {
	float dt = GameContext::GetInstance().GetDeltatime();
	time_ += dt;
	lockTime_ += dt;

	if (hasTarget) {
		// 消えている状態から出るときも吸い付きから
		if (changed || alpha_ <= 0.0f) { lockTime_ = 0.0f; }
		pos_ = pos;
		radius_ = radius;
	}
	alpha_ = std::clamp(alpha_ + (hasTarget ? kFadeSpeed : -kFadeSpeed) * dt, 0.0f, 1.0f);

	// ---- 回る輪(吸い付き: 大きい所から EaseOutCubic で縮む) ----
	float lock = std::clamp(lockTime_ / kLockTime, 0.0f, 1.0f);
	lock = 1.0f - std::pow(1.0f - lock, 3.0f);
	float lockScale = kLockStartScale + (1.0f - kLockStartScale) * lock;
	float ringRadius = (std::max)(radius_ * kRingScale * lockScale, 0.001f);
	ring_->transform_.translate = { pos_.x, kHeight, pos_.z };
	ring_->transform_.scale = { ringRadius, ringRadius, 1.0f };
	ring_->transform_.rotate.y += kRotateSpeed * dt;
	SetAlpha(ring_.get(), alpha_ * (0.5f + 0.5f * lock));

	// ---- 波紋(内側から広がって消える) ----
	float t = std::fmod(time_, kPulseInterval) / kPulseInterval;
	float pulseRadius = (std::max)(radius_ * kRingScale * (1.0f + kPulseSpread * t), 0.001f);
	pulse_->transform_.translate = { pos_.x, kHeight, pos_.z };
	pulse_->transform_.scale = { pulseRadius, pulseRadius, 1.0f };
	pulse_->transform_.rotate.y -= kRotateSpeed * 0.5f * dt;
	SetAlpha(pulse_.get(), alpha_ * lock * (1.0f - t) * 0.6f);
}

void TargetMarker::Draw() {
	if (alpha_ <= 0.0f) { return; }
	auto& render = GameContext::GetInstance().Render();
	render.DrawPrimitive(pulse_.get(), BlendMode::Add);
	render.DrawPrimitive(ring_.get(), BlendMode::Add);
}

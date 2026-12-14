#include "ItemBeacon.h"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace {
	constexpr float kFrameTime = 1.0f / 60.0f;
	// なめらかな光(下が濃く、上へ透けていく画像)
	constexpr const char* kGlowTexture = "Resources/Particle/beaconGradient.png";
	// 筋模様(上が濃く下が薄い画像。上下を返して使う)
	constexpr const char* kStreakTexture = "Resources/Debug/gradationLine.png";

	std::unique_ptr<Primitive> CreatePillar(const char* texture, bool flipV) {
		auto& asset = GameContext::GetInstance().Asset();
		std::unique_ptr<Primitive> pillar = asset.CreatePrimitive(asset.CreateMaterial(asset.LoadTexture(texture)), PrimitiveShape::Cylinder);
		MaterialData data = pillar->GetMaterial()->GetData();
		data.enableLighting = false;
		if (flipV) {
			Transform uv;
			uv.scale = { 1.0f, -1.0f, 1.0f };
			uv.translate = { 0.0f, 1.0f, 0.0f };
			data.uvTransform = MakeAffineMatrix(uv);
		}
		pillar->GetMaterial()->SetData(data);
		return pillar;
	}
}

ItemBeacon::ItemBeacon(const Vector3& pos, const Vector4& color, bool isForSale)
	: pos_(pos), color_(color), alphaRate_(isForSale ? kForSaleAlphaRate : 1.0f) {
	auto& asset = GameContext::GetInstance().Asset();

	glow_ = CreatePillar(kGlowTexture, false);
	streak_ = CreatePillar(kStreakTexture, true);
	core_ = CreatePillar(kGlowTexture, false);

	// 昇る光の粒
	particle_ = asset.CreateParticleSystem(asset.CreateMaterial(asset.LoadTexture("Resources/Particle/Fire/circle.png")), kParticleNum);
	particle_->SetColor({ 1.0f, 1.0f, 1.0f, 1.0f });
}

void ItemBeacon::Update(const Vector2& playerPos) {
	auto& ctx = GameContext::GetInstance();
	const float dt = ctx.GetDeltatime();
	time_ += dt;
	particle_->Update();

	// 近づいたら薄くする(アイテム本体や説明を見やすくする)
	const float distance = Length(ToXZ(pos_) - playerPos);
	const float targetRate = distance < kNearDistance ? kNearAlphaRate : 1.0f;
	nearRate_ += (targetRate - nearRate_) * (std::min)(kNearFadeSpeed * dt, 1.0f);

	// 下から伸びて出てくる
	float grow = std::clamp(time_ / kGrowTime, 0.0f, 1.0f);
	grow = 1.0f - (1.0f - grow) * (1.0f - grow) * (1.0f - grow); // EaseOutCubic
	const float heightScale = kHeight / kMeshHeight * grow;

	// ゆっくり明滅する
	const float pulse = 1.0f - kPulseDepth * 0.5f * (1.0f + std::sin(time_ * kPulseSpeed));
	const float alpha = alphaRate_ * nearRate_ * pulse;

	// 外側のやわらかい光
	glow_->transform_.translate = pos_;
	glow_->transform_.scale = { kOuterRadius, heightScale, kOuterRadius };
	SetPillarColor(glow_.get(), color_, kOuterAlpha * alpha);

	// 筋模様(回してゆらめかせる)
	streak_->transform_.translate = pos_;
	streak_->transform_.scale = { kStreakRadius, heightScale, kStreakRadius };
	streak_->transform_.rotate.y = time_ * kSpinSpeed;
	SetPillarColor(streak_.get(), color_, kStreakAlpha * alpha);

	// 中心の明るい芯(白に寄せる)
	const Vector4 coreColor = {
		color_.x + (1.0f - color_.x) * kCoreWhiteRate,
		color_.y + (1.0f - color_.y) * kCoreWhiteRate,
		color_.z + (1.0f - color_.z) * kCoreWhiteRate,
		1.0f
	};
	core_->transform_.translate = pos_;
	core_->transform_.scale = { kCoreRadius, heightScale, kCoreRadius };
	SetPillarColor(core_.get(), coreColor, kCoreAlpha * alpha);

	// 足元から光の粒が昇る
	emitTimer_ -= dt;
	if (emitTimer_ <= 0.0f) {
		emitTimer_ = kEmitInterval;
		const float angle = ctx.RandomFloat(0.0f, std::numbers::pi_v<float> * 2.0f);
		const float r = ctx.RandomFloat(0.0f, kOuterRadius);
		const float s = ctx.RandomFloat(kParticleSizeMin, kParticleSizeMax);
		ParticleEmitParam p;
		p.transform = { Vector3{ s, s, s }, {}, pos_ + Vector3{ std::cos(angle) * r, 0.1f, std::sin(angle) * r } };
		p.velocity = Vector3{ 0.0f, ctx.RandomFloat(kParticleRiseMin, kParticleRiseMax), 0.0f } * kFrameTime;
		p.drag = 1.0f;
		p.color = { coreColor.x, coreColor.y, coreColor.z, alphaRate_ * nearRate_ };
		p.lifeTime = ctx.RandomInt(kParticleLifeMin, kParticleLifeMax);
		p.endScale = 0.0f;
		particle_->Emit(p);
	}
}

void ItemBeacon::Draw() {
	auto& render = GameContext::GetInstance().Render();
	render.DrawPrimitive(glow_.get(), BlendMode::Add);
	render.DrawPrimitive(streak_.get(), BlendMode::Add);
	render.DrawPrimitive(core_.get(), BlendMode::Add);
	render.DrawParticle(particle_.get(), BlendMode::Add);
}

void ItemBeacon::SetPillarColor(Primitive* pillar, const Vector4& color, float alpha) {
	MaterialData data = pillar->GetMaterial()->GetData();
	data.color = { color.x, color.y, color.z, alpha };
	pillar->GetMaterial()->SetData(data);
}

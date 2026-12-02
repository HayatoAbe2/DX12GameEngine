#include "AmbientParticles.h"

namespace {
	constexpr float kFrameTime = 1.0f / 60.0f;
}

AmbientParticles::AmbientParticles() {
	auto& asset = GameContext::GetInstance().Asset();
	particle_ = asset.CreateParticleSystem(asset.CreateMaterial(asset.LoadTexture("Resources/Particle/Fire/circle.png")), kParticleNum);
	particle_->SetLifeTime(kMaxLifeTime);
	particle_->SetColor({ 1,1,1,1 });
}

void AmbientParticles::Update(const Vector3& center) {
	auto& ctx = GameContext::GetInstance();
	particle_->Update();

	if (++emitTimer_ < kEmitInterval) { return; }
	emitTimer_ = 0;

	ParticleEmitParam p;
	float s = ctx.RandomFloat(0.08f, 0.2f);
	p.transform = { Vector3{ s, s, s }, {}, Vector3{
		center.x + ctx.RandomFloat(-kRangeX, kRangeX),
		ctx.RandomFloat(kMinHeight, kMaxHeight),
		center.z + ctx.RandomFloat(-kRangeZ, kRangeZ) } };
	// ゆっくり漂って、少しずつ昇る
	p.velocity = Vector3{
		ctx.RandomFloat(-0.3f, 0.3f),
		ctx.RandomFloat(0.05f, 0.3f),
		ctx.RandomFloat(-0.3f, 0.3f) } * kFrameTime;
	float t = ctx.RandomFloat(0.0f, 1.0f);
	p.color = {
		kColorA.x + (kColorB.x - kColorA.x) * t,
		kColorA.y + (kColorB.y - kColorA.y) * t,
		kColorA.z + (kColorB.z - kColorA.z) * t,
		kColorA.w };
	p.lifeTime = ctx.RandomInt(kMinLifeTime, kMaxLifeTime);
	p.fadeIn = kFadeIn;
	particle_->Emit(p);
}

void AmbientParticles::Draw() {
	GameContext::GetInstance().Render().DrawParticle(particle_.get(), BlendMode::Add);
}

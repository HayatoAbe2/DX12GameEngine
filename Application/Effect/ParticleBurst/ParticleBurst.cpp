#include "ParticleBurst.h"

ParticleBurst::ParticleBurst(int capacity, int duration) : duration_(duration) {
	auto& asset = GameContext::GetInstance().Asset();
	particle_ = asset.CreateParticleSystem(asset.CreateMaterial(asset.LoadTexture("Resources/Particle/Fire/circle.png")), capacity);
	particle_->SetLifeTime(duration);
	particle_->SetColor({ 1,1,1,1 }); // 色は粒ごとに決める
}

void ParticleBurst::Update() {
	particle_->Update();
	++frame_;
}

void ParticleBurst::Draw() {
	GameContext::GetInstance().Render().DrawParticle(particle_.get(), BlendMode::Add);
}

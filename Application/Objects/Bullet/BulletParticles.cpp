#include "BulletParticles.h"

BulletParticles::BulletParticles() {
	AddSystem();
}

void BulletParticles::AddSystem() {
	auto& asset = GameContext::GetInstance().Asset();
	auto texture = asset.LoadTexture("Resources/Particle/Fire/circle.png");
	auto system = asset.CreateParticleSystem(asset.CreateMaterial(texture), kSystemParticleNum);
	system->SetColor({ 1,1,1,1 }); // 色は粒ごとに決める
	systems_.push_back(std::move(system));
}

void BulletParticles::Emit(const ParticleEmitParam& param) {
	for (const auto& system : systems_) {
		if (system->Emit(param)) { return; }
	}
	AddSystem();
	systems_.back()->Emit(param);
}

void BulletParticles::Update() {
	for (const auto& system : systems_) {
		system->Update();
	}
}

void BulletParticles::Draw() {
	auto& render = GameContext::GetInstance().Render();
	for (const auto& system : systems_) {
		render.DrawParticle(system.get(), BlendMode::Add);
	}
}

void BulletParticles::Clear() {
	for (const auto& system : systems_) {
		system->Clear();
	}
}

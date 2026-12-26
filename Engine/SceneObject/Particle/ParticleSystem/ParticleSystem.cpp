#include "ParticleSystem.h"
#include "Engine/Scene/Camera/Camera.h"
#include <algorithm>

void ParticleSystem::Initialize(std::unique_ptr<Material> material, int numInstance) {
	material_ = std::move(material);
	particles_.resize(numInstance);
	aliveCount_ = 0;
	nextFree_ = 0;
	drawCount_ = 0;
}

void ParticleSystem::InitializeGPUParticle() {
	// EmitterSphere初期化
	emitterSphereData_->count = 10;
	emitterSphereData_->frequency = 0.5f;
	emitterSphereData_->frequencyTime = 0;
	emitterSphereData_->translate = {};
	emitterSphereData_->radius = 1.0f;
	emitterSphereData_->emit = 0;
}

void ParticleSystem::Update() {
	if (aliveCount_ == 0) { return; }

	for (auto& particle : particles_) {
		if (particle.alive) {
			particle.transform.translate += particle.velocity;
			particle.velocity = particle.velocity * particle.drag + particle.acceleration;

			// フィールドの影響
			for (const auto& field : fields_) {
				field->Update(&particle);
			}

			// 時間
			particle.lifeTime--;
			if (particle.lifeTime < 0) {
				particle.alive = false;
				--aliveCount_;
			}
		}
	}
}

void ParticleSystem::Clear() {
	for (auto& particle : particles_) {
		particle.alive = false;
	}
	aliveCount_ = 0;
	drawCount_ = 0;
}

void ParticleSystem::UpdateEmitterForGPUParticle(float deltatime) {
	emitterSphereData_->frequencyTime += deltatime;

	if (emitterSphereData_->frequency <= emitterSphereData_->frequencyTime) {
		// emit可能
		emitterSphereData_->frequencyTime -= emitterSphereData_->frequency;
		emitterSphereData_->emit = 1;
	} else {
		emitterSphereData_->emit = 0;
	}
}

void ParticleSystem::PreDraw(Camera* camera) {
	drawCount_ = 0;
	if (aliveCount_ == 0) { return; }

	// 全部の粒で同じもの(カメラの向きとビュー射影行列)は1回だけ計算する
	const Matrix4x4 camRot = Multiply(MakeRotateXMatrix(camera->transform_.rotate.x),
		MakeRotateYMatrix(camera->transform_.rotate.y));
	const Matrix4x4 viewProjection = Multiply(camera->viewMatrix_, camera->projectionMatrix_);

	// 生きている粒だけを、バッファの先頭から詰めて書き込む
	for (auto& particle : particles_) {
		if (!particle.alive) { continue; }

		particle.transform.rotate.x = camera->transform_.rotate.x;
		particle.transform.rotate.y = camera->transform_.rotate.y;
		const Transform& transform = particle.transform;

		// 寿命で薄く(・小さく)する
		Vector4 color = particle.color;
		const int maxLife = (std::max)(particle.maxLifeTime > 0 ? particle.maxLifeTime : maxLifeTime_, 1);
		const float rate = std::clamp(float(particle.lifeTime) / float(maxLife), 0.0f, 1.0f);
		color.w *= rate;
		// 出てすぐは薄くしてふわっと出す
		if (particle.fadeIn > 0) {
			const float age = float(maxLife - particle.lifeTime);
			color.w *= std::clamp(age / float(particle.fadeIn), 0.0f, 1.0f);
		}
		const Vector3 scale = transform.scale * (std::max)(particle.endScale + (1.0f - particle.endScale) * rate, 0.001f);

		// カメラを向く回転(Z回転だけは粒ごと)
		const Matrix4x4 rotate = transform.rotate.z == 0.0f ? camRot : Multiply(MakeRotateZMatrix(transform.rotate.z), camRot);

		Matrix4x4 world = {};
		world.m[0][0] = scale.x * rotate.m[0][0];
		world.m[0][1] = scale.x * rotate.m[0][1];
		world.m[0][2] = scale.x * rotate.m[0][2];
		world.m[1][0] = scale.y * rotate.m[1][0];
		world.m[1][1] = scale.y * rotate.m[1][1];
		world.m[1][2] = scale.y * rotate.m[1][2];
		world.m[2][0] = scale.z * rotate.m[2][0];
		world.m[2][1] = scale.z * rotate.m[2][1];
		world.m[2][2] = scale.z * rotate.m[2][2];
		world.m[3][0] = transform.translate.x;
		world.m[3][1] = transform.translate.y;
		world.m[3][2] = transform.translate.z;
		world.m[3][3] = 1.0f;

		// WorldInverseTranspose はパーティクルのシェーダーで使わないので、作成時の単位行列のまま
		InstanceGPUData& data = instanceTransformationData_[drawCount_];
		data.WVP = Multiply(world, viewProjection);
		data.World = world;
		data.Color = color;
		++drawCount_;
	}
}

void ParticleSystem::SetColor(const Vector4& color) {
	for (auto& particle : particles_) {
		particle.color = color;
		auto data = material_->GetData();
		data.color = color;
		material_->SetData(data);
	}
}

Particle* ParticleSystem::FindFree() {
	const int num = int(particles_.size());
	if (aliveCount_ >= num) { return nullptr; }

	// 前回見つけた位置の次から、一周するまで探す
	for (int i = 0; i < num; ++i) {
		Particle& particle = particles_[nextFree_];
		nextFree_ = (nextFree_ + 1) % num;
		if (!particle.alive) { return &particle; }
	}
	return nullptr;
}

bool ParticleSystem::Emit(const Transform& baseTransform, const Vector3& velocity) {
	Particle* particle = FindFree();
	if (!particle) { return false; }

	++aliveCount_;
	particle->alive = true;
	particle->lifeTime = maxLifeTime_;
	particle->transform = baseTransform;
	particle->velocity = velocity;
	particle->maxLifeTime = 0;
	particle->acceleration = {};
	particle->drag = 1.0f;
	particle->endScale = 1.0f;
	particle->fadeIn = 0;
	return true;
}

bool ParticleSystem::Emit(const ParticleEmitParam& param) {
	Particle* particle = FindFree();
	if (!particle) { return false; }

	++aliveCount_;
	particle->alive = true;
	particle->maxLifeTime = param.lifeTime;
	particle->lifeTime = param.lifeTime > 0 ? param.lifeTime : maxLifeTime_;
	particle->transform = param.transform;
	particle->velocity = param.velocity;
	particle->color = param.color;
	particle->acceleration = param.acceleration;
	particle->drag = param.drag;
	particle->endScale = param.endScale;
	particle->fadeIn = param.fadeIn;
	return true;
}

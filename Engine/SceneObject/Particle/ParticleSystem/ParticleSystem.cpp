#include "ParticleSystem.h"
#include "Engine/Scene/Camera/Camera.h"
#include <algorithm>

void ParticleSystem::Initialize(std::unique_ptr<Material> material, int numInstance) {
	material_ = std::move(material);
	particles_.resize(numInstance);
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
			}
		}
	}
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
	std::vector<Transform> transforms;
	std::vector<Vector4> colors;
	std::vector<bool> alives;

	for (auto& particle : particles_) {

		particle.transform.rotate.x = camera->transform_.rotate.x;
		particle.transform.rotate.y = camera->transform_.rotate.y;
		Transform transform = particle.transform;
		Vector4 color = particle.color;

		if (particle.alive) {
			// 寿命で薄く(・小さく)する
			int maxLife = particle.maxLifeTime > 0 ? particle.maxLifeTime : maxLifeTime_;
			float rate = std::clamp(float(particle.lifeTime) / float((std::max)(maxLife, 1)), 0.0f, 1.0f);
			color.w *= rate;
			// 出てすぐは薄くしてふわっと出す
			if (particle.fadeIn > 0) {
				float age = float((std::max)(maxLife, 1) - particle.lifeTime);
				color.w *= std::clamp(age / float(particle.fadeIn), 0.0f, 1.0f);
			}
			// 0にすると逆行列が作れないので少しだけ残す
			transform.scale = transform.scale * (std::max)(particle.endScale + (1.0f - particle.endScale) * rate, 0.001f);
		} else {
			// 使っていないものは描かない
			color.w = 0.0f;
		}
		transforms.push_back(transform);
		colors.push_back(color);
		alives.push_back(particle.alive);
	}

	// WVPMatrixを作る
	for (int i = 0; i < particles_.size(); ++i) {
		Transform& t = transforms[i];

		// カメラのX/Y回転）
		Matrix4x4 camRot = Multiply(MakeRotateXMatrix(camera->transform_.rotate.x),
			MakeRotateYMatrix(camera->transform_.rotate.y));

		// Z回転
		Matrix4x4 rotZ = MakeRotateZMatrix(t.rotate.z);
		Matrix4x4 rotateMatrix = Multiply(rotZ, camRot);

		Matrix4x4 worldMatrix = {};
		worldMatrix.m[0][0] = t.scale.x * rotateMatrix.m[0][0];
		worldMatrix.m[0][1] = t.scale.x * rotateMatrix.m[0][1];
		worldMatrix.m[0][2] = t.scale.x * rotateMatrix.m[0][2];
		worldMatrix.m[1][0] = t.scale.y * rotateMatrix.m[1][0];
		worldMatrix.m[1][1] = t.scale.y * rotateMatrix.m[1][1];
		worldMatrix.m[1][2] = t.scale.y * rotateMatrix.m[1][2];
		worldMatrix.m[2][0] = t.scale.z * rotateMatrix.m[2][0];
		worldMatrix.m[2][1] = t.scale.z * rotateMatrix.m[2][1];
		worldMatrix.m[2][2] = t.scale.z * rotateMatrix.m[2][2];
		worldMatrix.m[3][0] = t.translate.x;
		worldMatrix.m[3][1] = t.translate.y;
		worldMatrix.m[3][2] = t.translate.z;
		worldMatrix.m[3][3] = 1.0f;


		Matrix4x4 worldViewProjectionMatrix = Multiply(worldMatrix, Multiply(camera->viewMatrix_, camera->projectionMatrix_));
		instanceTransformationData_[i].WVP = worldViewProjectionMatrix;
		instanceTransformationData_[i].World = worldMatrix;
		// 使っていないものは大きさ0(逆行列が作れないので単位行列)
		if (!alives[i]) {
			instanceTransformationData_[i].WVP = {};
			instanceTransformationData_[i].World = {};
			instanceTransformationData_[i].WorldInverseTranspose = MakeIdentity4x4();
			instanceTransformationData_[i].Color = colors[i];
			continue;
		}
		instanceTransformationData_[i].WorldInverseTranspose = Transpose(Inverse(worldMatrix));
		instanceTransformationData_[i].Color = colors[i];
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

void ParticleSystem::Emit(const Transform& baseTransform, const Vector3& velocity) {
	for (auto& particle : particles_) {
		if (!particle.alive) {
			particle.alive = true;
			particle.lifeTime = maxLifeTime_;
			particle.transform = baseTransform;
			particle.velocity = velocity;
			particle.maxLifeTime = 0;
			particle.acceleration = {};
			particle.drag = 1.0f;
			particle.endScale = 1.0f;
			particle.fadeIn = 0;
			break;
		}
	}
}

void ParticleSystem::Emit(const ParticleEmitParam& param) {
	for (auto& particle : particles_) {
		if (!particle.alive) {
			particle.alive = true;
			particle.maxLifeTime = param.lifeTime;
			particle.lifeTime = param.lifeTime > 0 ? param.lifeTime : maxLifeTime_;
			particle.transform = param.transform;
			particle.velocity = param.velocity;
			particle.color = param.color;
			particle.acceleration = param.acceleration;
			particle.drag = param.drag;
			particle.endScale = param.endScale;
			particle.fadeIn = param.fadeIn;
			break;
		}
	}
}

#include "DamageArea.h"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace {
	// 色を白に寄せる(弾の中心の明るい玉と同じ)
	Vector4 MixWhite(const Vector4& color, float t) {
		return {
			color.x + (1.0f - color.x) * t,
			color.y + (1.0f - color.y) * t,
			color.z + (1.0f - color.z) * t,
			color.w
		};
	}
}

DamageArea::DamageArea(DamageAreaParam param, Team team) {
	param_ = param;
	team_ = team;

	timer_.Start(param_.delay);

	// 判定が出るまでに時間があるときだけ予告を出す
	if (param_.showWarning && param_.delay > 0.0f) {
		CreateWarningRings();
	}
	if (param_.showLob && param_.delay > 0.0f) {
		auto& asset = GameContext::GetInstance().Asset();
		// 色は1粒ずつ決めるので、マテリアルは白
		lobParticle_ = asset.CreateParticleSystem(asset.CreateMaterial(asset.LoadTexture("Resources/Particle/Fire/circle.png")), kLobParticleNum);
		lobParticle_->SetLifeTime(kLobTrailLifeTime);
		lobParticle_->SetColor({ 1,1,1,1 });
	}
}

void DamageArea::Update() {
	isJustActivated_ = false;

	// タイマー処理
	timer_.Update();

	// 同じ相手に当たれるまでの時間を進める
	const float deltaTime = GameContext::GetInstance().GetDeltatime();
	for (HitRecord& record : hitRecords_) {
		record.remaining -= deltaTime;
	}
	std::erase_if(hitRecords_, [](const HitRecord& record) { return record.remaining <= 0.0f; });

	switch (phase_) {
	case AreaPhase::Warning:
		if (timer_.GetState() == TimerState::Finished) {
			phase_ = AreaPhase::Active;
			isJustActivated_ = true;
			timer_.Start(param_.duration);
		}
		break;

	case AreaPhase::Active:
		if (timer_.GetState() == TimerState::Finished) {
			phase_ = AreaPhase::Ended;
			timer_.Start(0);
		}
		break;

	case AreaPhase::Ended:
		if (timer_.GetState() == TimerState::Finished) {
			isDead_ = true;
		}
		break;
	}

	UpdateWarningRings();
}

void DamageArea::Draw() {
	auto& render = GameContext::GetInstance().Render();

	// 弓なりの弾(着弾したら新しくは出さず、残っている尾だけ消えていく)
	if (lobParticle_) {
		lobParticle_->Update();
		if (phase_ == AreaPhase::Warning) {
			EmitLob();
		}
		render.DrawParticle(lobParticle_.get(), BlendMode::Add);
	}

	// 予告の輪は、判定が出るまでだけ
	if (phase_ != AreaPhase::Warning || !outerRing_) { return; }

	render.DrawPrimitive(outerRing_.get(), BlendMode::Add);
	render.DrawPrimitive(fillRing_.get(), BlendMode::Add);
}

bool DamageArea::CanHit(const void* target) const {
	for (const HitRecord& record : hitRecords_) {
		if (record.target == target) { return false; }
	}
	return true;
}

void DamageArea::RecordHit(const void* target) {
	hitRecords_.push_back({ target, param_.hitInterval });
}

void DamageArea::CreateWarningRings() {
	auto& asset = GameContext::GetInstance().Asset();

	auto createRing = [&](float alpha) {
		auto ring = asset.CreatePrimitive(asset.CreateMaterial(asset.LoadTexture("Resources/Debug/gradationLine.png")), PrimitiveShape::Ring);
		ring->transform_.rotate.x = std::numbers::pi_v<float> / 2.0f; // 床に寝かせる
		ring->transform_.translate = { param_.circle.center.x, kRingHeight, param_.circle.center.y };
		MaterialData data = ring->GetMaterial()->GetData();
		data.enableLighting = false;
		data.color = { param_.color.x, param_.color.y, param_.color.z, alpha };
		ring->GetMaterial()->SetData(data);
		return ring;
	};
	outerRing_ = createRing(kOuterRingAlpha);
	fillRing_ = createRing(kFillRingAlpha);

	UpdateWarningRings();
}

void DamageArea::UpdateWarningRings() {
	if (!outerRing_) { return; }

	// 輪のモデルは外側の半径が1なので、大きさ = 半径
	const float radius = param_.circle.radius;
	outerRing_->transform_.scale = { radius, radius, 1.0f };

	// 判定が出るまでの進み具合で、内側の輪が外周まで広がる
	const float fillRadius = radius * WarningProgress();
	fillRing_->transform_.scale = { fillRadius, fillRadius, 1.0f };
}

float DamageArea::WarningProgress() const {
	if (phase_ != AreaPhase::Warning || param_.delay <= 0.0f) { return 1.0f; }
	return std::clamp(1.0f - timer_.GetRemaining() / param_.delay, 0.0f, 1.0f);
}

Vector3 DamageArea::LobPosition() const {
	// 判定が出る(着弾する)ときに、ちょうど着弾点に着く
	const float t = WarningProgress();
	const Vector3 land = { param_.circle.center.x, kLobLandHeight, param_.circle.center.y };
	const Vector3 linear = param_.lobStart + (land - param_.lobStart) * t;
	// 放物線: 真ん中(t = 0.5)で lobHeight だけ高くなる
	const float arc = 4.0f * param_.lobHeight * t * (1.0f - t);
	return linear + Vector3{ 0.0f, arc, 0.0f };
}

void DamageArea::EmitLob() {
	const Vector3 pos = LobPosition();
	const Vector4& color = param_.color;
	const float r = param_.lobRadius;

	// 外側のぼんやりした光
	{
		ParticleEmitParam p;
		p.transform = { Vector3{ r, r, r } * kLobGlowScale, {}, pos };
		p.color = { color.x, color.y, color.z, 0.8f };
		p.lifeTime = 1;
		lobParticle_->Emit(p);
	}
	// 中心の明るい玉
	{
		ParticleEmitParam p;
		p.transform = { Vector3{ r, r, r } * kLobCoreScale, {}, pos };
		p.color = MixWhite(color, kLobCoreWhiteness);
		p.lifeTime = 1;
		lobParticle_->Emit(p);
	}

	// 尾(前回の位置から今の位置までの間に並べて、速く動いても途切れないように)
	if (hasLobTrailPrev_) {
		const Vector3 diff = pos - lobTrailPrev_;
		const float distance = Length(diff);
		const int count = std::clamp(int(std::ceil(distance / (std::max)(r * 0.8f, 0.05f))), 1, kLobMaxTrailPerFrame);
		for (int i = 0; i < count; ++i) {
			const float t = float(i + 1) / float(count);
			ParticleEmitParam p;
			p.transform = { Vector3{ r, r, r } * kLobTrailScale, {}, lobTrailPrev_ + diff * t };
			p.color = { color.x, color.y, color.z, 0.7f };
			p.lifeTime = kLobTrailLifeTime;
			p.endScale = 0.15f;
			lobParticle_->Emit(p);
		}
	}
	lobTrailPrev_ = pos;
	hasLobTrailPrev_ = true;
}

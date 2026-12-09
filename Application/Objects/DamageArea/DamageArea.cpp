#include "DamageArea.h"
#include <algorithm>
#include <numbers>

DamageArea::DamageArea(DamageAreaParam param, Team team) {
	param_ = param;
	team_ = team;

	timer_.Start(param_.delay);

	// 判定が出るまでに時間があるときだけ、予告の輪を出す
	if (param_.showWarning && param_.delay > 0.0f) {
		CreateWarningRings();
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
	// 予告の輪は、判定が出るまでだけ
	if (phase_ != AreaPhase::Warning || !outerRing_) { return; }

	auto& render = GameContext::GetInstance().Render();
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

	// 判定が出るまでの進み具合(0 → 1)で、内側の輪が外周まで広がる
	float progress = 1.0f;
	if (phase_ == AreaPhase::Warning && param_.delay > 0.0f) {
		progress = std::clamp(1.0f - timer_.GetRemaining() / param_.delay, 0.0f, 1.0f);
	}
	const float fillRadius = radius * progress;
	fillRing_->transform_.scale = { fillRadius, fillRadius, 1.0f };
}

#include "ShotCooldownDisplay.h"
#include "Tuning/CharacterTuning.h"
#include "Sound/SePlayer.h"
#include "UI/UISettings.h"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace {
	// 輪のテクスチャ(CooldownRing.png)は、横 0.25～0.5 の範囲だけが見える。
	// 輪の u(上から1周で0→1)をこの範囲に写して、見える長さを変える
	constexpr float kArcUVScale = -0.25f;		// 向きを反対にして、画面で見て上から時計回りに満ちるようにする
	constexpr float kArcUVOffset = 0.75f;
	constexpr float kArcUVFull = 0.375f;		// 全周が見えるときは、見える範囲の真ん中だけを使う

	float EaseOutCubic(float t) { return 1.0f - std::pow(1.0f - t, 3.0f); }

	Vector4 WithAlpha(const Vector4& color, float alpha) { return { color.x, color.y, color.z, color.w * alpha }; }
}

ShotCooldownDisplay::ShotCooldownDisplay() {
	auto& asset = GameContext::GetInstance().Asset();

	auto createRing = [&]() {
		auto p = asset.CreatePrimitive(asset.CreateMaterial(asset.LoadTexture(kRingTexture)), PrimitiveShape::Ring);
		p->transform_.rotate.x = std::numbers::pi_v<float> / 2.0f;
		MaterialData data = p->GetMaterial()->GetData();
		data.enableLighting = false;
		p->GetMaterial()->SetData(data);
		return p;
		};
	footTrack_ = createRing();
	footFill_ = createRing();
	readyFlash_ = createRing();
	SetArc(footTrack_.get(), 1.0f);
	SetArc(readyFlash_.get(), 1.0f);

	muzzleGlow_ = asset.CreatePrimitive(asset.CreateMaterial(asset.LoadTexture(kDotTexture)), PrimitiveShape::Plane);
	MaterialData glowData = muzzleGlow_->GetMaterial()->GetData();
	glowData.enableLighting = false;
	muzzleGlow_->GetMaterial()->SetData(glowData);

	for (auto& dot : reticleDots_) {
		dot = asset.LoadSprite(kDotTexture);
		dot->SetPivot({ 0.5f, 0.5f });
		dot->SetSize(kReticleDotSize);
	}
	reticleCenter_ = asset.LoadSprite(kDotTexture);
	reticleCenter_->SetPivot({ 0.5f, 0.5f });
	reticleCenter_->SetSize(kReticleCenterSize);
}

void ShotCooldownDisplay::SetArc(Primitive* primitive, float progress) {
	Transform uv{ { 1.0f, 1.0f, 1.0f } };
	if (progress >= 1.0f) {
		uv.scale.x = 0.0f;
		uv.translate.x = kArcUVFull;
	} else {
		uv.scale.x = kArcUVScale;
		uv.translate.x = kArcUVOffset + kArcUVScale * std::clamp(progress, 0.0f, 1.0f);
	}
	MaterialData data = primitive->GetMaterial()->GetData();
	data.uvTransform = MakeAffineMatrix(uv);
	primitive->GetMaterial()->SetData(data);
}

void ShotCooldownDisplay::SetColor(Primitive* primitive, const Vector4& color) {
	MaterialData data = primitive->GetMaterial()->GetData();
	data.color = color;
	primitive->GetMaterial()->SetData(data);
}

void ShotCooldownDisplay::Update(const State& state, const Camera* camera) {
	auto& ctx = GameContext::GetInstance();
	const ShotCooldownTuning& tuning = ShotCooldownTuning::Get();
	const float dt = ctx.GetDeltatime();
	time_ += dt;

	hasWeapon_ = state.hasWeapon;

	// ---- 満ちていく表示(待ち時間が短い武器では出さない) ----
	const bool wasShowingProgress = showProgress_;
	showProgress_ = state.hasWeapon && state.isCooling && state.coolTime >= tuning.minCoolTime;
	progress_ = showProgress_ ? std::clamp(state.progress, 0.0f, 1.0f) : 1.0f;

	// ---- 撃てるようになった瞬間の知らせ ----
	if (wasShowingProgress && !state.isCooling && state.hasWeapon) {
		isFlashing_ = true;
		flashTime_ = 0.0f;
	}
	if (isFlashing_) {
		flashTime_ += dt;
		if (flashTime_ >= tuning.readyFlashTime) { isFlashing_ = false; }
	}
	const float flashT = isFlashing_ && tuning.readyFlashTime > 0.0f ? std::clamp(flashTime_ / tuning.readyFlashTime, 0.0f, 1.0f) : 1.0f;
	const float flashStrength = isFlashing_ ? 1.0f - flashT : 0.0f;	// 知らせの強さ(1 → 0)

	// ---- 撃てない知らせ(赤く点滅) ----
	if (state.dryFireCount != prevDryFireCount_) {
		prevDryFireCount_ = state.dryFireCount;
		dryFireTime_ = kDryFireTime;
	}
	dryFireTime_ = (std::max)(dryFireTime_ - dt, 0.0f);
	const bool dryFireBlink = dryFireTime_ > 0.0f && std::fmod(dryFireTime_, kDryFireBlinkInterval * 2.0f) > kDryFireBlinkInterval;

	// ---- 足元の輪 ----
	const float footRadius = (std::max)(tuning.footRingRadius, 0.001f);
	const Vector3 footPos = { state.footPosition.x, kHeight, state.footPosition.z };
	footTrack_->transform_.translate = footPos;
	footTrack_->transform_.scale = { footRadius, footRadius, 1.0f };
	SetColor(footTrack_.get(), dryFireBlink ? kDryFireColor : WithAlpha(kChargingColor, tuning.footRingTrackAlpha));

	footFill_->transform_.translate = footPos;
	footFill_->transform_.scale = { footRadius, footRadius, 1.0f };
	SetArc(footFill_.get(), progress_);
	SetColor(footFill_.get(), kChargingColor);

	// ---- 知らせの光の輪(足元から広がって消える) ----
	const float flashRadius = footRadius * (1.0f + (tuning.readyFlashScale - 1.0f) * EaseOutCubic(flashT));
	readyFlash_->transform_.translate = footPos;
	readyFlash_->transform_.scale = { flashRadius, flashRadius, 1.0f };
	SetColor(readyFlash_.get(), WithAlpha(kReadyColor, flashStrength));

	// ---- 銃口の光(撃った直後は小さく、撃てるようになると大きく光る) ----
	const float glowRate = showProgress_ ? kMuzzleGlowMinRate + (1.0f - kMuzzleGlowMinRate) * progress_ * progress_ : 1.0f;
	const float pulse = showProgress_ ? 0.0f : std::sin(time_ * kMuzzleGlowPulseSpeed) * kMuzzleGlowPulse;
	const float glowSize = tuning.muzzleGlowSize * (glowRate + pulse + kMuzzleGlowFlashScale * flashStrength);
	muzzleGlow_->transform_.translate = { state.muzzlePosition.x, state.muzzlePosition.y + kMuzzleGlowLift, state.muzzlePosition.z };
	muzzleGlow_->transform_.scale = { glowSize, glowSize, 1.0f };
	if (camera) {
		// カメラの方を向ける
		muzzleGlow_->transform_.rotate = camera->transform_.rotate;
	}
	const Vector4 glowColor = dryFireBlink ? kDryFireColor : (showProgress_ ? kChargingColor : kReadyColor);
	SetColor(muzzleGlow_.get(), WithAlpha(glowColor, showProgress_ ? glowRate : 1.0f));

	// ---- 照準(マウスの位置。コントローラーのときはプレイヤーから狙う向きに離した位置) ----
	Vector2 center = ctx.NdcToUI(state.mouseNdc);
	if (state.useGamepad && camera) {
		const Vector3 playerNdc = camera->WorldToNdc(state.footPosition);
		const Vector2 playerUI = ctx.NdcToUI({ playerNdc.x, playerNdc.y });
		// ワールドのzは画面の上(UI座標ではyが下向きなので反対にする)
		center = playerUI + Vector2(state.aimDirection.x, -state.aimDirection.y) * tuning.reticleGamepadDistance;
	}
	reticleCenter_->SetPosition(center);
	reticleCenter_->SetColor(dryFireBlink ? kDryFireColor : kReadyColor);

	const float reticleRadius = tuning.reticleRadius * (1.0f + kReticleFlashScale * flashStrength);
	const int litCount = showProgress_ ? int(progress_ * float(kReticleDotCount)) : kReticleDotCount;
	for (int i = 0; i < kReticleDotCount; ++i) {
		// 上から時計回り(UI座標はyが下向き)
		const float angle = 2.0f * std::numbers::pi_v<float> * float(i) / float(kReticleDotCount);
		reticleDots_[i]->SetPosition(center + Vector2(std::sin(angle), -std::cos(angle)) * reticleRadius);

		Vector4 color;
		if (dryFireBlink) {
			color = kDryFireColor;
		} else if (i < litCount) {
			color = showProgress_ ? kChargingColor : kReadyColor;
		} else {
			color = WithAlpha(kChargingColor, kReticleUnlitAlpha);
		}
		reticleDots_[i]->SetColor(color);
	}
}

void ShotCooldownDisplay::Draw() {
	if (!hasWeapon_) { return; }
	auto& render = GameContext::GetInstance().Render();
	const ShotCooldownTuning& tuning = ShotCooldownTuning::Get();
	const bool dryFiring = dryFireTime_ > 0.0f;

	// 足元(待っている間と、撃てないとき)
	if (tuning.showFootRing && UISettings::ShowMarkers() && (showProgress_ || dryFiring)) {
		render.DrawPrimitive(footTrack_.get());
		if (showProgress_) {
			render.DrawPrimitive(footFill_.get(), BlendMode::Add);
		}
	}
	if (tuning.showReadyFlash && isFlashing_ && UISettings::ShowMarkers()) {
		render.DrawPrimitive(readyFlash_.get(), BlendMode::Add);
	}

	// 銃口
	if (tuning.showMuzzleGlow) {
		render.DrawPrimitive(muzzleGlow_.get(), BlendMode::Add);
	}

	// 照準
	if (tuning.showReticle && UISettings::ShowUI()) {
		for (auto& dot : reticleDots_) {
			render.DrawSprite(dot.get());
		}
		render.DrawSprite(reticleCenter_.get());
	}
}

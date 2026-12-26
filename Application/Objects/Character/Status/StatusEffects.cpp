#include "StatusEffects.h"
#include "RunRandom/RunRandom.h"
#include "Burn/BurnTuning.h"
#include "Freeze/FreezeTuning.h"
#include "Slow/SlowTuning.h"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace {
	// ---- 炎の粒 ----
	constexpr int kBurnParticleNum = 48;
	constexpr float kBurnEmitInterval = 0.04f;		// 出す間隔(秒)
	constexpr float kBurnParticleRiseMin = 1.5f;	// 昇る速さ(1秒あたり)
	constexpr float kBurnParticleRiseMax = 3.0f;
	constexpr float kBurnParticleSizeMin = 0.12f;
	constexpr float kBurnParticleSizeMax = 0.25f;
	constexpr int kBurnParticleLifeMin = 20;		// 寿命(フレーム)
	constexpr int kBurnParticleLifeMax = 35;
	constexpr float kBurnParticleHeight = 0.3f;		// 出す高さ(足元から)
	constexpr Vector4 kBurnParticleColor = { 1.0f, 0.45f, 0.1f, 1.0f };
	constexpr float kFrameTime = 1.0f / 60.0f;		// 1秒あたりの速さを、1フレームあたりにする

	// ---- 凍結の色 ----
	constexpr Vector4 kFrozenColor = { 0.35f, 0.75f, 1.0f, 1.0f };			// 凍っている間の色(氷の色で塗る)
	constexpr Vector4 kFreezeStackColor = { 0.55f, 0.76f, 1.0f, 1.0f };	// 凍る直前に、元の色へ掛ける青
}

bool StatusEffects::Add(const StatusStack& stack, const StatusModifier& modifier, StatusTarget target) {
	AddBurn(stack.burn, modifier.burn, target);
	return AddFreeze(stack.freeze, modifier, target);
}

bool StatusEffects::AddFreeze(float amount, const StatusModifier& modifier, StatusTarget target) {
	// 凍っている間は溜まらない(確率の抽選もしない)
	if (freeze_.IsFrozen()) { return false; }

	const StackTuning& tuning = FreezeTuning::Get().stack;
	// 確率で、通常の敵がちょうど凍る数を足す(強い敵はスタックが溜まるだけ)
	if (modifier.freezeChance > 0.0f &&
		RunRandom::Get().Float(RandomStream::AI, 0.0f, 1.0f) < modifier.freezeChance) {
		amount += tuning.thresholdNormal;
	}
	return freeze_.AddStack(amount, tuning.GetThreshold(target), tuning.duration);
}

void StatusEffects::AddBurn(float amount, const BurnModifier& modifier, StatusTarget target) {
	// 燃えている間は溜まらない(確率の抽選もしない)
	if (burn_.IsBurning()) { return; }

	const BurnTuning& tuning = BurnTuning::Get();
	amount = (std::max)(amount, 0.0f) * modifier.stackRate;
	// 確率で、通常の敵がちょうど燃える量を足す(強い敵はゲージが進むだけ)
	if (modifier.igniteChance > 0.0f &&
		RunRandom::Get().Float(RandomStream::AI, 0.0f, 1.0f) < modifier.igniteChance) {
		amount += tuning.stack.thresholdNormal;
	}

	// 発動したときの値(発動した瞬間の値で固定する)
	BurnParam param;
	param.damage = tuning.damage * modifier.damageRate;
	param.interval = tuning.interval * modifier.intervalRate;
	param.duration = tuning.stack.duration * modifier.durationRate;
	if (!burn_.AddStack(amount, tuning.stack.GetThreshold(target), param)) { return; }

	// 初めて燃えたときに炎の粒を作る
	if (!burnParticle_) {
		auto& asset = GameContext::GetInstance().Asset();
		burnParticle_ = asset.CreateParticleSystem(asset.CreateMaterial(asset.LoadTexture("Resources/Particle/Fire/circle.png")), kBurnParticleNum);
		burnParticle_->SetColor({ 1.0f, 1.0f, 1.0f, 1.0f });
	}
	burnEmitTimer_ = 0.0f;
}

void StatusEffects::AddSlow() {
	slowTimer_.Start(SlowTuning::Get().duration);
}

float StatusEffects::Update(const Vector3& position, float radius) {
	const StackTuning& burn = BurnTuning::Get().stack;
	const StackTuning& freeze = FreezeTuning::Get().stack;
	const float dt = GameContext::GetInstance().GetDeltatime();

	slowTimer_.Update();
	freeze_.Update(dt, freeze.decayDelay, freeze.decaySpeed);
	const float damage = burn_.Update(dt, burn.decayDelay, burn.decaySpeed);
	EmitBurnParticle(position, radius, dt);
	return damage;
}

void StatusEffects::UpdateParticle() {
	if (burnParticle_) { burnParticle_->Update(); }
}

void StatusEffects::EmitBurnParticle(const Vector3& position, float radius, float dt) {
	if (!burn_.IsBurning() || !burnParticle_) { return; }

	// 燃えている間は体から炎の粒が昇る
	auto& ctx = GameContext::GetInstance();
	burnEmitTimer_ -= dt;
	while (burnEmitTimer_ <= 0.0f) {
		burnEmitTimer_ += kBurnEmitInterval;
		const float angle = ctx.RandomFloat(0.0f, std::numbers::pi_v<float> * 2.0f);
		const float r = ctx.RandomFloat(0.0f, radius);
		const float s = ctx.RandomFloat(kBurnParticleSizeMin, kBurnParticleSizeMax);
		ParticleEmitParam p;
		p.transform = { Vector3{ s, s, s }, {}, position + Vector3{ std::cos(angle) * r, kBurnParticleHeight, std::sin(angle) * r } };
		p.velocity = Vector3{ 0.0f, ctx.RandomFloat(kBurnParticleRiseMin, kBurnParticleRiseMax), 0.0f } * kFrameTime;
		p.drag = 1.0f;
		p.color = kBurnParticleColor;
		p.lifeTime = ctx.RandomInt(kBurnParticleLifeMin, kBurnParticleLifeMax);
		p.endScale = 0.0f;
		burnParticle_->Emit(p);
	}
}

void StatusEffects::Clear() {
	burn_.Clear();
	freeze_.Clear();
	slowTimer_.Reset();
}

float StatusEffects::GetMoveSpeedRate() const {
	const float slowRate = slowTimer_.IsActive() ? SlowTuning::Get().speedRate : 1.0f;
	return slowRate * freeze_.GetMoveSpeedRate(FreezeTuning::Get().minSpeedRate);
}

void StatusEffects::ApplyTint(Model& model, const Vector4* baseColor) {
	const bool isFrozen = freeze_.IsFrozen();
	const float strength = isFrozen ? 1.0f : freeze_.GetStackRate();
	if (strength <= 0.0f && !isTinted_) { return; }
	isTinted_ = strength > 0.0f;

	// 溜まっている間は、元の色に強さに応じて青を掛ける(強さ0なら元の色に戻る)
	// 凍っている間は、テクスチャを外して氷の色で塗る(青を掛けるだけだと、赤やオレンジの体が黒っぽくなる)
	auto mat = model.GetMaterials();
	auto& defaultMat = model.GetData()->defaultMaterials_;
	for (int i = 0; i < int(mat.size()) && i < int(defaultMat.size()); ++i) {
		const Vector4 base = baseColor ? *baseColor : defaultMat[i]->GetData().color;
		MaterialData data = mat[i]->GetData();
		if (isFrozen) {
			data.useTexture = 0;
			data.color = { kFrozenColor.x, kFrozenColor.y, kFrozenColor.z, base.w };
		} else {
			data.useTexture = defaultMat[i]->GetData().useTexture;
			data.color = {
				base.x * Lerp(1.0f, kFreezeStackColor.x, strength),
				base.y * Lerp(1.0f, kFreezeStackColor.y, strength),
				base.z * Lerp(1.0f, kFreezeStackColor.z, strength),
				base.w
			};
		}
		mat[i]->SetData(data);
	}
}

void StatusEffects::DrawParticle() {
	if (burnParticle_) {
		GameContext::GetInstance().Render().DrawParticle(burnParticle_.get(), BlendMode::Add);
	}
}

void StatusEffects::DrawIcon(const Vector3& position, float radius) {
	icon_.Draw(position, radius, burn_, freeze_);
}

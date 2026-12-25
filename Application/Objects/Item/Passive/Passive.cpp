#include "Passive.h"
#include "PassiveText.h"
#include "RunLogger/RunLogger.h"
#include "RunRandom/RunRandom.h"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <numbers>

namespace {
	constexpr const char* kWhiteTexture = "Resources/Debug/white1x1.png";
	constexpr float kDegToRad = std::numbers::pi_v<float> / 180.0f;

	// ---- いつも働く効果 ----
	void ApplyToWeapon(const ReserveReloadEffect& effect, Weapon* subWeapon) {
		if (subWeapon) {
			subWeapon->GetModifier()[int(ModifierStats::coolTime)].multiply *= effect.coolTimeRate;
		}
	}
	void ApplyToWeapon(const IgniteEffect&, Weapon*) {}

	void ApplyToBurn(const ReserveReloadEffect&, BurnModifier&) {}
	void ApplyToBurn(const IgniteEffect& effect, BurnModifier& modifier) {
		// 2つ持っていれば、確率は重ねて上がる
		modifier.AddIgniteChance(effect.chance);
	}
}

Passive::Passive(std::shared_ptr<const PassiveData> data, PassiveContext ctx) : passiveCtx_(ctx) {
	auto& asset = GameContext::GetInstance().Asset();

	sprite_ = asset.LoadSprite(kWhiteTexture);
	sprite_->SetPivot({ 0.5f,0.5f });
	sprite_->SetSize(kSpriteSize);

	// 説明の背景(大きさは文字に合わせる)
	background_ = asset.LoadSprite(kWhiteTexture);
	background_->SetPivot({ 0.5f,0.5f });
	background_->SetColor({ 0,0,0,0.5f });

	SetData(std::move(data));
}

void Passive::SetData(std::shared_ptr<const PassiveData> data) {
	data_ = std::move(data);
	intervalTimers_.assign(data_->rules.size(), Timer{});

	// アイコン(画像が無ければ白のまま)
	auto& ctx = GameContext::GetInstance();
	const std::string imagePath = kPassiveImageDir + data_->image;
	std::error_code ec;
	const bool hasImage = !data_->image.empty() && std::filesystem::exists(imagePath, ec);
	iconTexture_ = ctx.Asset().LoadTexture(hasImage ? imagePath : kWhiteTexture);
	sprite_->SetTexture(iconTexture_);

	// 名前と説明の大きさ
	description_ = PassiveText::Format(*data_);
	TextStyle nameStyle;
	nameStyle.size = kNameFontSize;
	nameSize_ = data_->name.empty() ? Vector2{} : ctx.Render().MeasureString(data_->name, nameStyle);
	TextStyle style;
	style.size = kDescriptionFontSize;
	descriptionSize_ = description_.empty() ? Vector2{} : ctx.Render().MeasureString(description_, style);
	background_->SetSize(BlockSize() + kBackgroundPadding * 2.0f);
}

Vector2 Passive::BlockSize() const {
	if (data_->name.empty()) { return descriptionSize_; }
	return {
		(std::max)(nameSize_.x, descriptionSize_.x),
		nameSize_.y + kNameGap + descriptionSize_.y
	};
}

void Passive::Draw() {
	auto render = GameContext::GetInstance().Render();
	render.DrawSprite(sprite_.get());
}

void Passive::DrawDescription() {
	if (description_.empty()) { return; }
	auto& render = GameContext::GetInstance().Render();

	// 背景
	background_->SetPosition(descriptionPos_);
	render.DrawSprite(background_.get());

	// 名前+説明のかたまりの上端
	Vector2 block = BlockSize();
	float top = descriptionPos_.y - block.y * 0.5f;

	// 名前(中央ぞろえ)
	if (!data_->name.empty()) {
		TextStyle nameStyle;
		nameStyle.size = kNameFontSize;
		nameStyle.color = kNameColor;
		render.DrawString(data_->name, { descriptionPos_.x - nameSize_.x * 0.5f, top }, nameStyle);
		top += nameSize_.y + kNameGap;
	}

	// 説明(中央ぞろえ)
	TextStyle style;
	style.size = kDescriptionFontSize;
	render.DrawString(description_, { descriptionPos_.x - descriptionSize_.x * 0.5f, top }, style);
}

// ----------------------------------------------------------------
// 効果
// ----------------------------------------------------------------

void Passive::Update([[maybe_unused]] Weapon* weapon, Weapon* subWeapon) {
	for (Timer& timer : intervalTimers_) { timer.Update(); }

	for (const AlwaysEffect& variant : data_->always) {
		std::visit([&](const auto& effect) { ApplyToWeapon(effect, subWeapon); }, variant);
	}
}

void Passive::ModifyBurn(BurnModifier& modifier) const {
	for (const AlwaysEffect& variant : data_->always) {
		std::visit([&](const auto& effect) { ApplyToBurn(effect, modifier); }, variant);
	}
}

void Passive::OnTrigger(PassiveTrigger trigger, const Vector2& pos, Character* self, bool fromPassive) {
	for (size_t i = 0; i < data_->rules.size(); ++i) {
		const PassiveRule& rule = data_->rules[i];
		if (rule.trigger != trigger) { continue; }
		if (fromPassive && !rule.chainFromPassive) { continue; }
		if (intervalTimers_[i].IsActive()) { continue; }
		// 必ず発動するときは乱数を使わない
		if (rule.chance < 1.0f && RunRandom::Get().Float(RandomStream::AI, 0.0f, 1.0f) >= rule.chance) { continue; }

		if (rule.interval > 0.0f) { intervalTimers_[i].Start(rule.interval); }
		for (const TriggerEffect& variant : rule.effects) {
			std::visit([&](const auto& effect) { Apply(effect, pos, self); }, variant);
		}
	}
}

void Passive::Apply(const ShootEffect& effect, const Vector2& pos, Character* self) {
	BulletData data{};
	data.damage = effect.damage;
	data.radius = effect.radius;
	data.speed = effect.speed;
	data.lifeTime = effect.lifeTime;
	data.knockback = effect.knockback;
	data.color = effect.color;
	data.source = GetName(); // ログ用
	data.isFromPassive = true;

	for (int i = 0; i < effect.count; ++i) {
		const float angle = (2.0f * std::numbers::pi_v<float> / effect.count) * i + effect.startAngle * kDegToRad;
		const Vector2 direction = { std::cos(angle), std::sin(angle) };
		passiveCtx_.bulletManager->AddBullet(std::make_unique<Bullet>(pos, direction, data, self));
	}
}

void Passive::Apply(const HealEffect& effect, const Vector2&, Character* self) {
	self->Heal(effect.amount);
}

void Passive::Apply(const AreaDamageEffect& effect, const Vector2& pos, Character*) {
	Circle area;
	area.center = pos;
	area.radius = effect.radius;
	for (auto& e : passiveCtx_.enemyManager->GetEnemies()) {
		Circle body;
		body.center = ToXZ(e->GetTransform().translate);
		body.radius = e->GetRadius();

		if (CheckCollision(area, body) && !e->IsDead()) {
			const float hpBefore = e->GetStatus().hp;
			e->Hit(effect.damage, pos, effect.knockback);
			RunLogger::Get().DealDamage(GetName(), hpBefore - (std::max)(e->GetStatus().hp, 0.0f));
		}
	}
}

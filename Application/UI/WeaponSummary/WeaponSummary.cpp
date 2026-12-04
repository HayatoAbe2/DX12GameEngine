#include "WeaponSummary.h"
#include <algorithm>
#include <cmath>
#include <format>

WeaponSummaryUI::WeaponSummaryUI() {
	auto& ctx = GameContext::GetInstance();
	auto& asset = ctx.Asset();

	// 枠(角丸の外枠・アイコン枠・区切り線を1枚にした画像)
	frame_ = asset.LoadSprite("Resources/Images/UI/WeaponSummary/SummaryFrame.png");
	frame_->SetPivot({ 0.0f,0.0f });
	frame_->SetSize(kFrameSize);

	// 武器アイコン(装備UIと同じ画像)
	const std::array<const char*, size_t(IconType::Count)> iconPaths = {
		"Resources/Images/Control/equipmentAssaultRifle.png",
		"Resources/Images/Control/equipmentPistol.png",
		"Resources/Images/Control/equipmentShotgun.png",
		"Resources/Images/Control/equipmentSpellbook.png",
		"Resources/Images/Control/equipmentWavegun.png",
	};
	for (size_t i = 0; i < icons_.size(); ++i) {
		icons_[i] = asset.LoadSprite(iconPaths[i]);
		icons_[i]->SetPivot({ 0.5f,0.5f });
		icons_[i]->SetSize({ kIconSize, kIconSize });
	}

	// 項目名
	stats_[kDamage].label = "ダメージ";
	stats_[kBullet].label = "弾数";
	stats_[kReload].label = "リロード(1発)";
}

void WeaponSummaryUI::Update(const WeaponData& data) {
	isActive_ = true;
	SetContents(data);
	UpdateSlide();
}

void WeaponSummaryUI::Update() {
	// 表示内容は残したまま引っ込める
	isActive_ = false;
	UpdateSlide();
}

void WeaponSummaryUI::UpdateSlide() {
	float dt = GameContext::GetInstance().GetDeltatime();
	float step = dt / kSlideDuration;
	slide_ = std::clamp(slide_ + (isActive_ ? step : -step), 0.0f, 1.0f);
}

void WeaponSummaryUI::SetContents(const WeaponData& data) {
	// ---- ダメージ ----
	float damage = data.bullet.damage;
	std::string damageText = FormatNumber(damage);
	if (data.traits.charge) {
		// 溜めなし～最大まで溜めたとき
		damageText += "~" + FormatNumber(damage + data.traits.charge->damage);
	}
	// 1回の射撃で複数発出る場合は 発数 を付ける
	int shotCount = 1;
	if (data.traits.multiShot) { shotCount *= data.traits.multiShot->count; }
	if (data.traits.burst) { shotCount *= data.traits.burst->count; }
	if (shotCount > 1) {
		damageText += std::format("×{}", shotCount);
	}
	stats_[kDamage].value = damageText;

	// ---- 最大連続発射数(最大チャージ) ----
	stats_[kBullet].value = std::format("{}", int(std::floor(data.stats.maxCharge)));

	// ---- リロード時間(1発分) ----
	stats_[kReload].value = std::format("{:.2f}s", data.stats.chargeTime);

	// ---- 説明 ----
	description_ = data.description;

	// ---- 名前 ----
	name_ = data.GetDisplayName();

	// ---- アイコン(レア度で色分け) ----
	icon_ = FindIcon(data.modelName);
	if (icon_) {
		Vector4 color = { 1.0f,1.0f,1.0f,1.0f };
		switch (data.rarity) {
		case Rarity::Common:    color = { 0.5f,0.5f,0.5f,1.0f }; break;
		case Rarity::Rare:      color = { 0.1f,0.1f,0.7f,1.0f }; break;
		case Rarity::Epic:      color = { 0.8f,0.1f,0.8f,1.0f }; break;
		case Rarity::Legendary: color = { 1.0f,0.8f,0.0f,1.0f }; break;
		default: break;
		}
		icon_->SetColor(color);
	}

	// ---- 名前の色(枠が明るいので、レア度の色を濃くしたもの) ----
	switch (data.rarity) {
	case Rarity::Rare:      nameColor_ = { 0.1f,0.15f,0.6f,1.0f }; break;
	case Rarity::Epic:      nameColor_ = { 0.55f,0.05f,0.55f,1.0f }; break;
	case Rarity::Legendary: nameColor_ = { 0.7f,0.45f,0.0f,1.0f }; break;
	default:                nameColor_ = kTextColor; break;
	}
}

Sprite* WeaponSummaryUI::FindIcon(const std::string& modelName) {
	if (modelName == "AssaultRifle.obj") { return icons_[size_t(IconType::AssaultRifle)].get(); }
	if (modelName == "Pistol.obj") { return icons_[size_t(IconType::Pistol)].get(); }
	if (modelName == "Shotgun.obj") { return icons_[size_t(IconType::Shotgun)].get(); }
	if (modelName == "Spellbook.obj") { return icons_[size_t(IconType::Spellbook)].get(); }
	if (modelName == "Wavegun.obj") { return icons_[size_t(IconType::Wavegun)].get(); }
	return nullptr;
}

std::string WeaponSummaryUI::FormatNumber(float value) {
	// 小数第1位まで。整数なら小数点を付けない
	float rounded = std::round(value * 10.0f) / 10.0f;
	if (std::fabs(rounded - std::round(rounded)) < 0.001f) {
		return std::format("{}", int(std::round(rounded)));
	}
	return std::format("{:.1f}", rounded);
}

void WeaponSummaryUI::Draw() {
	if (slide_ <= 0.0f) return;

	auto& render = GameContext::GetInstance().Render();

	// 出入り(EaseOutCubic)
	float t = 1.0f - std::pow(1.0f - slide_, 3.0f);
	float shownY = kScreenHeight - kFrameSize.y - kBottomMargin;
	float hiddenY = kScreenHeight + kHiddenOffset;
	Vector2 origin = {
		(kScreenWidth - kFrameSize.x) * 0.5f,
		hiddenY + (shownY - hiddenY) * t
	};

	// 枠
	frame_->SetPosition(origin);
	render.DrawSprite(frame_.get());

	// アイコン
	if (icon_) {
		icon_->SetPosition(origin + kIconCenter);
		render.DrawSprite(icon_);
	}

	// ステータス
	TextStyle labelStyle;
	labelStyle.size = kLabelFontSize;
	labelStyle.color = kLabelColor;
	TextStyle valueStyle;
	valueStyle.size = kValueFontSize;
	valueStyle.color = kTextColor;
	for (int i = 0; i < kStatCount; ++i) {
		render.DrawString(stats_[i].label, origin + Vector2{ kStatX[i], kLabelY }, labelStyle);
		render.DrawString(stats_[i].value, origin + Vector2{ kStatX[i], kValueY }, valueStyle);
	}

	// 名前
	if (!name_.empty()) {
		TextStyle nameStyle;
		nameStyle.size = kNameFontSize;
		nameStyle.color = nameColor_;
		render.DrawString(name_, origin + kNamePos, nameStyle);
	}

	// 説明
	if (!description_.empty()) {
		TextStyle descStyle;
		descStyle.size = kDescriptionFontSize;
		descStyle.color = kTextColor;
		descStyle.maxWidth = kDescriptionMaxWidth;
		render.DrawString(description_, origin + kDescriptionPos, descStyle);
	}
}

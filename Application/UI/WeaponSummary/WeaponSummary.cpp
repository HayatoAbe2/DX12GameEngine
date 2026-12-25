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

	// 武器アイコン(装備UIと同じ見た目)
	icon_ = std::make_unique<WeaponIconSprite>();
	icon_->SetPivot({ 0.5f,0.5f });
	icon_->SetSize({ kIconSize, kIconSize });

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

	// ---- ブレ(設置攻撃は置く位置のずれ、それ以外は撃つ向きのずれ(度)) ----
	if (data.stats.spread <= 0.0f) {
		spreadText_ = "なし";
	} else if (data.traits.areaAttack) {
		spreadText_ = "±" + FormatNumber(data.stats.spread);
	} else {
		spreadText_ = "±" + FormatNumber(data.stats.spread) + "°";
	}

	// ---- 状態異常の蓄積(1回当たったときに溜まる量) ----
	statusTexts_.clear();
	if (const auto& burn = data.bullet.traits.onHitEnemy.burn; burn && burn->buildup > 0.0f) {
		statusTexts_.push_back({ "炎上 +" + FormatNumber(burn->buildup), kBurnTextColor });
	}
	if (const auto& freeze = data.bullet.traits.onHitEnemy.freeze; freeze && freeze->stack > 0.0f) {
		statusTexts_.push_back({ "凍結 +" + FormatNumber(freeze->stack), kFreezeTextColor });
	}

	// ---- 説明 ----
	description_ = data.description;

	// ---- 名前 ----
	name_ = data.GetDisplayName();

	// ---- アイコン(レア度で色分け) ----
	icon_->SetWeapon(data);
	{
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
	icon_->SetPosition(origin + kIconCenter);
	icon_->Draw();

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

	// ブレ
	render.DrawString("ブレ", origin + kSpreadLabelPos, labelStyle);
	TextStyle spreadStyle;
	spreadStyle.size = kSpreadValueFontSize;
	spreadStyle.color = kTextColor;
	render.DrawString(spreadText_, origin + kSpreadValuePos, spreadStyle);

	// 状態異常の蓄積
	Vector2 statusPos = origin + kStatusPos;
	for (const StatusText& status : statusTexts_) {
		TextStyle statusStyle;
		statusStyle.size = kStatusFontSize;
		statusStyle.color = status.color;
		render.DrawString(status.text, statusPos, statusStyle);
		statusPos = statusPos + kStatusSpacing;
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

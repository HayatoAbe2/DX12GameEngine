#include "UIDrawer.h"
#include "Objects/Character/Player/Player.h"
#include "Objects/Item/ItemManager.h"
#include "Map/FloorManager/FloorManager.h"
#include "UI/Icons/UIIcons.h"
#include <Objects/Item/World/WorldWeapon/WorldWeapon.h>
#include "Controller.h"
#include "UI/Icons/ControlIcons.h"
#include "UI/UIStyle.h"
#include <algorithm>
#include <cmath>
#include <format>

UIDrawer::UIDrawer(Player* player, FloorManager* floorManager, ItemManager* itemManager, const EnemyManager* enemyManager) : player_(player), floorManager_(floorManager), itemManager_(itemManager) {
	bossHpBar_ = std::make_unique<BossHpBar>(enemyManager);
	money_ = std::make_unique<MoneyUI>(player_->GetWallet());
	nextRoom_ = std::make_unique<NextRoomUI>(floorManager, player_);
	passive_ = std::make_unique<PassiveUI>(player);
	weaponSummary_ = std::make_unique<WeaponSummaryUI>();
	DamagePopupUI::Clear();

	equipment_ = std::make_unique<EquipmentUI>();
	equipment_->Initialize(player);

	auto& ctx = GameContext::GetInstance();
	auto& asset = ctx.Asset();

#pragma region PlayerUI
	life_ = asset.LoadSprite("Resources/Images/UI/gauge.png");
	life_->SetSize(kLifeBarSize);
	life_->SetPosition(kLifeBarPos);
	damage_ = asset.LoadSprite("Resources/Debug/white1x1.png");
	damage_->SetSize(kLifeBarSize);
	damage_->SetPosition(kLifeBarPos);
	lifeBack_ = asset.LoadSprite("Resources/Images/UI/gauge.png");
	lifeBack_->SetSize(kLifeBarSize);
	lifeBack_->SetPosition(kLifeBarPos);
	lifeBack_->SetColor(kLifeBackColor);
	// 枠(バーの外側に枠の太さぶん広げる)
	lifeFrame_ = asset.LoadSprite("Resources/Images/UI/HpFrame.png");
	lifeFrame_->SetSize(kLifeBarSize + Vector2{ kLifeFrameWidth * 2, kLifeFrameWidth * 2 });
	lifeFrame_->SetPosition(kLifeBarPos - Vector2{ kLifeFrameWidth, kLifeFrameWidth });

	lowHpVignette_ = asset.LoadSprite("Resources/Images/UI/LowHpVignette.png");
	lowHpVignette_->SetPivot({ 0.0f, 0.0f });
	lowHpVignette_->SetPosition({ 0.0f, 0.0f });

#pragma endregion

	dodgeControlKey_ = asset.LoadSprite(ControlIcons::kKeyboardTexture);
	dodgeControlKey_->SetSize(kDodgeControlUIData.size);
	dodgeControlKey_->SetPosition(kDodgeControlUIData.pos);
	ControlIcons::SetCell(dodgeControlKey_.get(), ControlIcons::kKeySpace);
	dodgeControlPad_ = asset.LoadSprite(ControlIcons::kPadTexture);
	dodgeControlPad_->SetSize(kDodgeControlUIData.size);
	dodgeControlPad_->SetPosition(kDodgeControlUIData.pos);
	ControlIcons::SetCell(dodgeControlPad_.get(), ControlIcons::kPadLT); // 描画のたびに押しているかで切り替える

	dodge_ = asset.LoadSprite("Resources/Images/Control/Dodge.png");
	dodge_->SetSize(kDodgeUIData.size);
	dodge_->SetPosition(kDodgeUIData.pos);
	dodgeFill_ = asset.LoadSprite("Resources/Images/Control/Dodge.png");
	dodgeFill_->SetPosition(kDodgeUIData.pos); // 描画のたびに、たまった分に合わせて位置と高さを決める
}

void UIDrawer::Update() {
	auto& ctx = GameContext::GetInstance();
	auto& input = ctx.Input();

	if (input.gamepad.IsConnected()) {
		if (input.keyboard.IsRelease(DIK_F)) { UpdatePlayerUI(); }
	} else {
		if (input.gamepad.IsRelease(XINPUT_GAMEPAD_A)) { UpdatePlayerUI(); }
	}

	// hp
	float hpRate = player_->GetHP() / player_->GetMaxHP();
	hpRate = std::clamp(hpRate, 0.0f, 1.0f);
	life_->SetTextureRect(0, 0, hpRate * kGaugeTextureSize.x, kGaugeTextureSize.y);
	life_->SetSize({ hpRate * kLifeBarSize.x, kLifeBarSize.y });

	float hp = player_->GetHP();
	if (hp != whiteLife_) {
		if (hp >= whiteLife_) {
			whiteLife_ = hp;
		} else {
			whiteLife_ -= kWhiteGaugeSpeed;
		}

		float preHPRate = std::clamp(whiteLife_ / player_->GetMaxHP(), 0.0f, 1.0f);
		damage_->SetTextureRect(0, 0, preHPRate * kGaugeTextureSize.x, kGaugeTextureSize.y);
		damage_->SetSize({ preHPRate * kLifeBarSize.x, kLifeBarSize.y });
	}

	// 画面の縁の赤
	{
		float dt = ctx.GetDeltatime();
		float hpNow = player_->GetHP();
		if (prevHp_ >= 0.0f && hpNow < prevHp_) {
			hitFlash_ = 1.0f;
		}
		prevHp_ = hpNow;
		hitFlash_ = (std::max)(hitFlash_ - dt / kHitFlashTime, 0.0f);

		float rate = std::clamp(hpNow / player_->GetMaxHP(), 0.0f, 1.0f);
		float lowHp = 0.0f;
		if (rate <= kLowHpRate && hpNow > 0.0f) {
			// 少ないほど濃く速く脈打つ
			float danger = 1.0f - rate / kLowHpRate;
			vignetteTime_ += dt * (kPulseSpeedBase + kPulseSpeedDanger * danger);
			float pulse = 0.5f + 0.5f * std::sin(vignetteTime_); // 0~1
			lowHp = (kPulseAlphaBase + kPulseAlphaDanger * danger) * (kPulseMinRate + (1.0f - kPulseMinRate) * pulse);
		}
		vignetteAlpha_ = (std::max)(lowHp, hitFlash_ * kHitFlashAlpha);
	}

	bossHpBar_->Update(ctx.GetDeltatime());
	equipment_->Update();
	nextRoom_->Update();
	DamagePopupUI::Update();

	if (WorldWeapon* weapon = dynamic_cast<WorldWeapon*>(itemManager_->GetInteractive())) {
		weaponSummary_->Update(weapon->GetWeaponData());
	} else {
		weaponSummary_->Update();
	}
}

void UIDrawer::Draw() {
	auto& ctx = GameContext::GetInstance();
	auto& input = ctx.Input();
	auto& render = ctx.Render();

	nextRoom_->Draw();

	// ダメージ数値(ほかのUIより奥)
	DamagePopupUI::Draw();

	// 画面の縁の赤
	if (vignetteAlpha_ > kVignetteMinAlpha) {
		// ウィンドウ全体の縁(縦横比が違うときの余白も含めて)
		const WindowConfig::UIRect screen = ctx.GetUIVisibleRect();
		lowHpVignette_->SetPosition(screen.origin);
		lowHpVignette_->SetSize(screen.size);
		lowHpVignette_->SetColor({ 1.0f, 1.0f, 1.0f, vignetteAlpha_ });
		render.DrawSprite(lowHpVignette_.get());
	}

	// プレイヤーUI
#pragma region PlayerUI
	// 操作(回避のクールダウン中は暗くして、たまった分だけ下から明るくする)
	const bool dodgeCooling = player_->IsDodgeCoolingDown();
	const Vector4 dodgeColor = dodgeCooling ? kDodgeCooldownColor : kDodgeReadyColor;
	dodge_->SetColor(dodgeColor);
	render.DrawSprite(dodge_.get());
	if (dodgeCooling) {
		const float progress = std::clamp(player_->GetDodgeCooldownProgress(), 0.0f, 1.0f);
		if (progress > 0.0f) {
			// 下から上に増やす。表示の高さと、画像の切り取る高さを同じ割合で縮め、下端をそろえる(画像は伸び縮みしない)
			const Vector2 textureSize = dodgeFill_->GetTextureSize();
			const float emptyRate = 1.0f - progress;
			dodgeFill_->SetPosition({ kDodgeUIData.pos.x, kDodgeUIData.pos.y + kDodgeUIData.size.y * emptyRate });
			dodgeFill_->SetSize({ kDodgeUIData.size.x, kDodgeUIData.size.y * progress });
			dodgeFill_->SetTextureRect(0.0f, textureSize.y * emptyRate, textureSize.x, textureSize.y * progress);
			dodgeFill_->SetColor(kDodgeReadyColor);
			render.DrawSprite(dodgeFill_.get());
		}
	}
	if (input.gamepad.IsConnected()) {
		const bool pressed = input.gamepad.GetLTrigger() >= kTriggerThreshold;
		ControlIcons::SetCell(dodgeControlPad_.get(), pressed ? ControlIcons::kPadLTPressed : ControlIcons::kPadLT);
		dodgeControlPad_->SetColor(dodgeColor);
		render.DrawSprite(dodgeControlPad_.get());
	} else {
		dodgeControlKey_->SetColor(dodgeColor);
		render.DrawSprite(dodgeControlKey_.get());
	}

	// hp
	render.DrawSprite(lifeBack_.get());
	render.DrawSprite(damage_.get());
	render.DrawSprite(life_.get());
	render.DrawSprite(lifeFrame_.get());

	// 現在HP / 最大HP(バーの上)
	{
		TextStyle labelStyle;
		labelStyle.size = kLifeLabelSize;
		labelStyle.color = UIStyle::kLabelColor;
		labelStyle.outlineWidth = UIStyle::kTextOutlineWidth;
		TextStyle valueStyle = labelStyle;
		valueStyle.size = kLifeValueSize;
		valueStyle.color = UIStyle::kValueColor;

		std::string label = "HP";
		std::string value = std::format("{} / {}",
			int(std::ceil((std::max)(player_->GetHP(), 0.0f))), int(std::ceil(player_->GetMaxHP())));
		Vector2 labelSize = render.MeasureString(label, labelStyle);
		Vector2 valueSize = render.MeasureString(value, valueStyle);
		// 下をそろえる
		float bottom = kLifeTextPos.y + valueSize.y;
		render.DrawString(label, { kLifeTextPos.x, bottom - labelSize.y }, labelStyle);
		render.DrawString(value, { kLifeTextPos.x + labelSize.x + UIStyle::kLabelValueGap, kLifeTextPos.y }, valueStyle);
	}

#pragma endregion

	bossHpBar_->Draw(); // パッシブの説明より奥
	equipment_->Draw();
	DrawWeaponName();
	money_->Draw();
	passive_->Draw();
	DrawRoomCount();
	weaponSummary_->Draw();

}

void UIDrawer::DrawRoomCount() {
	if (!floorManager_) { return; }
	auto& ctx = GameContext::GetInstance();
	auto& render = ctx.Render();

	TextStyle labelStyle;
	labelStyle.size = kRoomLabelSize;
	labelStyle.color = UIStyle::kLabelColor;
	labelStyle.outlineWidth = UIStyle::kTextOutlineWidth;
	TextStyle valueStyle = labelStyle;
	valueStyle.size = kRoomCountSize;
	valueStyle.color = UIStyle::kValueColor;

	// 「部屋 現在/最終」(スタートの部屋は0。最後の部屋はボス)
	const int maxDepth = floorManager_->GetMaxDepth();
	const int depth = std::clamp(floorManager_->GetCurrentDepth(), 0, maxDepth);
	std::string label = "部屋";
	std::string value = std::format("{} / {}", depth, maxDepth);
	Vector2 labelSize = render.MeasureString(label, labelStyle);
	Vector2 valueSize = render.MeasureString(value, valueStyle);

	// 右上にそろえる(下をそろえる)
	const float right = ctx.GetUISize().x - kScreenMargin;
	const float top = kScreenMargin * 0.5f;
	const float bottom = top + valueSize.y;
	render.DrawString(value, { right - valueSize.x, top }, valueStyle);
	render.DrawString(label, { right - valueSize.x - UIStyle::kLabelValueGap - labelSize.x, bottom - labelSize.y }, labelStyle);
}

void UIDrawer::DrawWeaponName() {
	Weapon* weapon = player_->GetWeapon();
	if (!weapon) { return; }
	auto& render = GameContext::GetInstance().Render();

	TextStyle style;
	style.size = kWeaponNameSize;
	style.color = UIIcons::RarityColor(weapon->GetData().rarity);
	style.outlineWidth = UIStyle::kTextOutlineWidth;

	const std::string& name = weapon->GetData().GetDisplayName();
	Vector2 size = render.MeasureString(name, style);
	render.DrawString(name, kWeaponNameRightBottom - size, style);
}

void UIDrawer::UpdatePlayerUI() {
}

void UIDrawer::UpdateStageUI() {
}

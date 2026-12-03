#include "UIDrawer.h"
#include "Objects/Character/Player/Player.h"
#include "Objects/Item/ItemManager.h"
#include "Map/FloorManager/FloorManager.h"
#include "UI/Icons/UIIcons.h"
#include <Objects/Item/World/WorldWeapon/WorldWeapon.h>
#include "Controller.h"
#include <algorithm>
#include <cmath>
#include <format>

UIDrawer::UIDrawer(Player* player, FloorManager* floorManager, ItemManager* itemManager) : player_(player), floorManager_(floorManager), itemManager_(itemManager) {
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
	lifeBack_->SetColor({ 0.2f,0.2f,0.2f,1 });
	// 枠(バーの外側に枠の太さぶん広げる)
	lifeFrame_ = asset.LoadSprite("Resources/Images/UI/HpFrame.png");
	lifeFrame_->SetSize(kLifeBarSize + Vector2{ kLifeFrameWidth * 2, kLifeFrameWidth * 2 });
	lifeFrame_->SetPosition(kLifeBarPos - Vector2{ kLifeFrameWidth, kLifeFrameWidth });

	lowHpVignette_ = asset.LoadSprite("Resources/Images/UI/LowHpVignette.png");
	lowHpVignette_->SetPivot({ 0.0f, 0.0f });
	lowHpVignette_->SetPosition({ 0.0f, 0.0f });

#pragma endregion

	dodgeControlKey_ = asset.LoadSprite("Resources/Images/Control/KeyboardAndMouse.dds");
	dodgeControlKey_->SetSize(dodgeControlUIData_.size);
	dodgeControlKey_->SetPosition(dodgeControlUIData_.pos);
	dodgeControlKey_->SetTextureRect(64 * 16, 64 * 4, 64, 64);
	dodgeControlPad_ = asset.LoadSprite("Resources/Images/Control/XboxController.png");
	dodgeControlPad_->SetSize(dodgeControlUIData_.size);
	dodgeControlPad_->SetPosition(dodgeControlUIData_.pos);
	dodgeControlPad_->SetTextureRect(64 * 6, 64 * 8, 64, 64);

	dodge_ = asset.LoadSprite("Resources/Images/Control/Dodge.png");
	dodge_->SetSize(dodgeUIData_.size);
	dodge_->SetPosition(dodgeUIData_.pos);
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
	life_->SetTextureRect(0, 0, hpRate * 290, 68);
	life_->SetSize({ hpRate * kLifeBarSize.x, kLifeBarSize.y });

	float hp = player_->GetHP();
	if (hp != whiteLife_) {
		if (hp >= whiteLife_) {
			whiteLife_ = hp;
		} else {
			whiteLife_ -= whiteGaugeSpeed_;
		}

		float preHPRate = std::clamp(whiteLife_ / player_->GetMaxHP(), 0.0f, 1.0f);
		damage_->SetTextureRect(0, 0, preHPRate * 290, 68);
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
			vignetteTime_ += dt * (4.0f + 4.0f * danger);
			float pulse = 0.5f + 0.5f * std::sin(vignetteTime_);
			lowHp = (0.35f + 0.35f * danger) * (0.6f + 0.4f * pulse);
		}
		vignetteAlpha_ = (std::max)(lowHp, hitFlash_ * kHitFlashAlpha);
	}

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
	if (vignetteAlpha_ > 0.001f) {
		lowHpVignette_->SetSize(ctx.GetRenderWindowSize());
		lowHpVignette_->SetColor({ 1.0f, 1.0f, 1.0f, vignetteAlpha_ });
		render.DrawSprite(lowHpVignette_.get());
	}

	// プレイヤーUI
#pragma region PlayerUI
	// 操作
	render.DrawSprite(dodge_.get());
	if (input.gamepad.IsConnected()) {
		if (input.gamepad.GetLTrigger() >= kTriggerThreshold) {
			dodgeControlPad_->SetTextureRect(64 * 1, 64 * 2, 64, 64);
		} else {
			dodgeControlPad_->SetTextureRect(64 * 2, 64 * 2, 64, 64);
		}
		render.DrawSprite(dodgeControlPad_.get());
	} else {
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
		labelStyle.color = { 0.85f,0.85f,0.85f,1 };
		labelStyle.outlineWidth = 3.0f;
		TextStyle valueStyle = labelStyle;
		valueStyle.size = kLifeValueSize;
		valueStyle.color = { 1,1,1,1 };

		std::string label = "HP";
		std::string value = std::format("{} / {}",
			int(std::ceil((std::max)(player_->GetHP(), 0.0f))), int(std::ceil(player_->GetMaxHP())));
		Vector2 labelSize = render.MeasureString(label, labelStyle);
		Vector2 valueSize = render.MeasureString(value, valueStyle);
		// 下をそろえる
		float bottom = kLifeTextPos.y + valueSize.y;
		render.DrawString(label, { kLifeTextPos.x, bottom - labelSize.y }, labelStyle);
		render.DrawString(value, { kLifeTextPos.x + labelSize.x + 8.0f, kLifeTextPos.y }, valueStyle);
	}

#pragma endregion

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
	labelStyle.color = { 0.85f,0.85f,0.85f,1 };
	labelStyle.outlineWidth = 3.0f;
	TextStyle valueStyle = labelStyle;
	valueStyle.size = kRoomCountSize;
	valueStyle.color = { 1,1,1,1 };

	// 「部屋 現在/最終」(スタートの部屋は0。最後の部屋はボス)
	const int maxDepth = floorManager_->GetMaxDepth();
	const int depth = std::clamp(floorManager_->GetCurrentDepth(), 0, maxDepth);
	std::string label = "部屋";
	std::string value = std::format("{} / {}", depth, maxDepth);
	Vector2 labelSize = render.MeasureString(label, labelStyle);
	Vector2 valueSize = render.MeasureString(value, valueStyle);

	// 右上にそろえる(下をそろえる)
	const float right = ctx.GetRenderWindowSize().x - kScreenMargin;
	const float top = kScreenMargin * 0.5f;
	const float bottom = top + valueSize.y;
	render.DrawString(value, { right - valueSize.x, top }, valueStyle);
	render.DrawString(label, { right - valueSize.x - 8.0f - labelSize.x, bottom - labelSize.y }, labelStyle);
}

void UIDrawer::DrawWeaponName() {
	Weapon* weapon = player_->GetWeapon();
	if (!weapon) { return; }
	auto& render = GameContext::GetInstance().Render();

	TextStyle style;
	style.size = kWeaponNameSize;
	style.color = UIIcons::RarityColor(weapon->GetData().rarity);
	style.outlineWidth = 3.0f;

	const std::string& name = weapon->GetData().GetDisplayName();
	Vector2 size = render.MeasureString(name, style);
	render.DrawString(name, kWeaponNameRightBottom - size, style);
}

void UIDrawer::UpdatePlayerUI() {
}

void UIDrawer::UpdateStageUI() {
}

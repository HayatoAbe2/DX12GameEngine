#include "EquipmentUI.h"
#include "Objects/Character/Player/Player.h"
#include "Objects/Weapon/Weapon.h"
#include "Controller.h"
#include "UI/Icons/ControlIcons.h"

Vector4 EquipmentUI::RarityIconColor(Rarity rarity) {
	switch (rarity) {
	case Rarity::Rare:		return { 0.1f,0.1f,0.7f,1.0f };
	case Rarity::Epic:		return { 0.8f,0.1f,0.8f,1.0f };
	case Rarity::Legendary:	return { 1.0f,0.8f,0.0f,1.0f };
	default:				return { 0.5f,0.5f,0.5f,1.0f };
	}
}

Sprite* EquipmentUI::SelectIcon(const std::string& modelName, bool isMain, Sprite* current) const {
	if (modelName == "AssaultRifle.obj") { return isMain ? equipAssaultRifle_.get() : equipAssaultRifle2_.get(); }
	if (modelName == "Pistol.obj") { return isMain ? equipPistol_.get() : equipPistol2_.get(); }
	if (modelName == "Shotgun.obj") { return isMain ? equipShotgun_.get() : equipShotgun2_.get(); }
	if (modelName == "Spellbook.obj") { return isMain ? equipFireBall_.get() : equipFireBall2_.get(); }
	if (modelName == "Wavegun.obj") { return isMain ? equipWavegun_.get() : equipWavegun2_.get(); }
	return current;
}

void EquipmentUI::Initialize(Player* player) {
	player_ = player;

	auto& ctx = GameContext::GetInstance();
	auto& asset = ctx.Asset();

	equipAssaultRifle_ = asset.LoadSprite("Resources/Images/Control/equipmentAssaultRifle.png");
	equipPistol_ = asset.LoadSprite("Resources/Images/Control/equipmentPistol.png");
	equipShotgun_ = asset.LoadSprite("Resources/Images/Control/equipmentShotgun.png");
	equipFireBall_ = asset.LoadSprite("Resources/Images/Control/equipmentSpellbook.png");
	equipWavegun_ = asset.LoadSprite("Resources/Images/Control/equipmentWavegun.png");

	equipAssaultRifle2_ = asset.LoadSprite("Resources/Images/Control/equipmentAssaultRifle.png");
	equipPistol2_ = asset.LoadSprite("Resources/Images/Control/equipmentPistol.png");
	equipShotgun2_ = asset.LoadSprite("Resources/Images/Control/equipmentShotgun.png");
	equipFireBall2_ = asset.LoadSprite("Resources/Images/Control/equipmentSpellbook.png");
	equipWavegun2_ = asset.LoadSprite("Resources/Images/Control/equipmentWavegun.png");

	equipment_ = equipPistol_.get();
	equipment2_ = equipShotgun_.get();

	// 操作
	shootUIKey = asset.LoadSprite(ControlIcons::kKeyboardTexture);
	shootUIKey->SetSize(kShootUIData.size);
	shootUIKey->SetPosition(kShootUIData.pos);
	ControlIcons::SetCell(shootUIKey.get(), ControlIcons::kMouseLeft);
	swapUIKey = asset.LoadSprite(ControlIcons::kKeyboardTexture);
	swapUIKey->SetSize(kSwapUIData.size);
	swapUIKey->SetPosition(kSwapUIData.pos);
	ControlIcons::SetCell(swapUIKey.get(), ControlIcons::kKeyTab);
	shootUIPad = asset.LoadSprite(ControlIcons::kPadTexture);
	shootUIPad->SetSize(kShootUIData.size);
	shootUIPad->SetPosition(kShootUIData.pos);
	ControlIcons::SetCell(shootUIPad.get(), ControlIcons::kPadRT);
	swapUIPad = asset.LoadSprite(ControlIcons::kPadTexture);
	swapUIPad->SetSize(kSwapUIData.size);
	swapUIPad->SetPosition(kSwapUIData.pos);
	ControlIcons::SetCell(swapUIPad.get(), ControlIcons::kPadRB);

	ammo_ = asset.LoadSprite("Resources/Debug/White1x1.png");
	ammo_->SetSize(kMainWeaponUIData.size);
	ammo_->SetPosition(kMainWeaponUIData.pos);
	ammo2_ = asset.LoadSprite("Resources/Debug/White1x1.png");
	ammo2_->SetSize(kSubWeaponUIData.size);
	ammo2_->SetPosition(kSubWeaponUIData.pos);
}

void EquipmentUI::Update() {
	if (player_->GetWeapon() != nullptr) {
		// 所持武器レア度
		auto weapon = player_->GetWeapon();

		// 武器アイコン(アイコンを選んでから、レア度の色を付ける)
		equipment_ = SelectIcon(weapon->GetData().modelName, true, equipment_);
		equipment_->SetColor(RarityIconColor(weapon->GetData().rarity));
		equipment_->SetSize(kMainWeaponUIData.size);
		equipment_->SetPosition(kMainWeaponUIData.pos);

		auto weapon2 = player_->GetSubWeapon();
		if (weapon2 != nullptr) {
			// 二個目
			equipment2_ = SelectIcon(weapon2->GetData().modelName, false, equipment2_);
			equipment2_->SetColor(RarityIconColor(weapon2->GetData().rarity));
			equipment2_->SetSize(kSubWeaponUIData.size);
			equipment2_->SetPosition(kSubWeaponUIData.pos);

			const float usedRate2 = 1.0f - weapon2->GetCharge() / weapon2->GetData().stats.maxCharge;
			ammo2_->SetSize({ kSubWeaponUIData.size.x * usedRate2, kSubWeaponUIData.size.y });
			ammo2_->SetColor(kAmmoColor);
		}

		const float usedRate = 1.0f - weapon->GetCharge() / weapon->GetData().stats.maxCharge;
		ammo_->SetSize({ kMainWeaponUIData.size.x * usedRate, kMainWeaponUIData.size.y });
		ammo_->SetColor(kAmmoColor);
	}
}

void EquipmentUI::Draw() {
	auto& ctx = GameContext::GetInstance();
	auto& input = ctx.Input();
	auto& render = ctx.Render();

	// 装備
	auto weapon = player_->GetWeapon();
	if (weapon != nullptr) {
		if (input.gamepad.IsConnected()) {
			const bool pressed = input.gamepad.GetRTrigger() >= kTriggerThreshold;
			ControlIcons::SetCell(shootUIPad.get(), pressed ? ControlIcons::kPadRTPressed : ControlIcons::kPadRT);
			render.DrawSprite(shootUIPad.get());
		} else {
			render.DrawSprite(shootUIKey.get());
		}
		render.DrawSprite(equipment_);
		render.DrawSprite(ammo_.get());
	}

	auto subWeapon = player_->GetSubWeapon();
	if (subWeapon != nullptr) {
		if (input.gamepad.IsConnected()) {
			// RB の表示(LB でも切り替えられるので、どちらを押しても押した表示にする)
			const bool pressed = input.gamepad.IsPress(XINPUT_GAMEPAD_RIGHT_SHOULDER) || input.gamepad.IsPress(XINPUT_GAMEPAD_LEFT_SHOULDER);
			ControlIcons::SetCell(swapUIPad.get(), pressed ? ControlIcons::kPadRBPressed : ControlIcons::kPadRB);
			render.DrawSprite(swapUIPad.get());
		} else {
			render.DrawSprite(swapUIKey.get());
		}
		render.DrawSprite(equipment2_);
		render.DrawSprite(ammo2_.get());
	}
}

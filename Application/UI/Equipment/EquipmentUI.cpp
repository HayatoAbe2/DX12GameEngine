#include "EquipmentUI.h"
#include "Objects/Character/Player/Player.h"
#include "Objects/Weapon/Weapon.h"
#include "Controller.h"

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
	shootUIKey = asset.LoadSprite("Resources/Images/Control/KeyboardAndMouse.dds");
	shootUIKey->SetSize(shootUIData_.size);
	shootUIKey->SetPosition(shootUIData_.pos);
	shootUIKey->SetTextureRect(64 * 14, 64 * 2, 64, 64);
	swapUIKey = asset.LoadSprite("Resources/Images/Control/KeyboardAndMouse.dds");
	swapUIKey->SetSize(swapUIData_.size);
	swapUIKey->SetPosition(swapUIData_.pos);
	swapUIKey->SetTextureRect(64 * 5, 64 * 3, 64, 64);
	shootUIPad = asset.LoadSprite("Resources/Images/Control/XboxController.png");
	shootUIPad->SetSize(shootUIData_.size);
	shootUIPad->SetPosition(shootUIData_.pos);
	shootUIPad->SetTextureRect(64 * 7, 64 * 2, 64, 64);
	swapUIPad = asset.LoadSprite("Resources/Images/Control/XboxController.png");
	swapUIPad->SetSize(swapUIData_.size);
	swapUIPad->SetPosition(swapUIData_.pos);
	swapUIPad->SetTextureRect(64 * 4, 64 * 2, 64, 64); // RB

	ammo_ = asset.LoadSprite("Resources/Debug/White1x1.png");
	ammo_->SetSize({150, 150});
	ammo_->SetPosition({1100, 530});
	ammo2_ = asset.LoadSprite("Resources/Debug/White1x1.png");
	ammo2_->SetSize({85, 85});
	ammo2_->SetPosition({1165, 433 });
}

void EquipmentUI::Update() {
	if (player_->GetWeapon() != nullptr) {
		// 所持武器レア度
		auto weapon = player_->GetWeapon();
		switch (weapon->GetData().rarity) {
		case Rarity::Common:
			equipment_->SetColor({ 0.5f,0.5f,0.5f,1.0f });
			break;
		case Rarity::Rare:
			equipment_->SetColor({ 0.1f,0.1f,0.7f,1.0f });
			break;
		case Rarity::Epic:
			equipment_->SetColor({ 0.8f,0.1f,0.8f,1.0f });
			break;
		case Rarity::Legendary:
			equipment_->SetColor({ 1.0f,0.8f,0.0f,1.0f });
			break;
		}

		// 武器アイコン
		if (weapon->GetData().modelName == "AssaultRifle.obj") {
			equipment_ = equipAssaultRifle_.get();
		} else if (weapon->GetData().modelName == "Pistol.obj") {
			equipment_ = equipPistol_.get();
		} else if (weapon->GetData().modelName == "Shotgun.obj") {
			equipment_ = equipShotgun_.get();
		} else if (weapon->GetData().modelName == "Spellbook.obj") {
			equipment_ = equipFireBall_.get();
		} else if (weapon->GetData().modelName == "Wavegun.obj") {
			equipment_ = equipWavegun_.get();
		}
		equipment_->SetSize({ 150, 150 });
		equipment_->SetPosition({ 1100, 530 });

		auto weapon2 = player_->GetSubWeapon();
		if (weapon2 != nullptr) {
			// 二個目
			switch (weapon2->GetData().rarity) {
			case Rarity::Common:
				equipment2_->SetColor({ 0.5f,0.5f,0.5f,1.0f });
				break;
			case Rarity::Rare:
				equipment2_->SetColor({ 0.1f,0.1f,0.7f,1.0f });
				break;
			case Rarity::Epic:
				equipment2_->SetColor({ 0.8f,0.1f,0.8f,1.0f });
				break;
			case Rarity::Legendary:
				equipment2_->SetColor({ 1.0f,0.8f,0.0f,1.0f });
				break;
			}

			// 武器アイコン
			if (weapon2->GetData().modelName == "AssaultRifle.obj") {
				equipment2_ = equipAssaultRifle2_.get();
			} else if (weapon2->GetData().modelName == "Pistol.obj") {
				equipment2_ = equipPistol2_.get();
			} else if (weapon2->GetData().modelName == "Shotgun.obj") {
				equipment2_ = equipShotgun2_.get();
			} else if (weapon2->GetData().modelName == "Spellbook.obj") {
				equipment2_ = equipFireBall2_.get();
			} else if (weapon2->GetData().modelName == "Wavegun.obj") {
				equipment2_ = equipWavegun2_.get();
			}

			equipment2_->SetSize({ 85, 85 });
			equipment2_->SetPosition({ 1165, 433 }); 

			ammo2_->SetSize({ 85 * (1.0f - weapon2->GetCharge() / weapon2->GetData().stats.maxCharge), 85 });
			ammo2_->SetColor({ 1,1,1,0.5f });
		}

		
		ammo_->SetSize({ 150 * (1.0f - weapon->GetCharge() / weapon->GetData().stats.maxCharge), 150 });
		ammo_->SetColor({ 1,1,1,0.5f });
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
			if (input.gamepad.GetRTrigger() >= kTriggerThreshold) {
				shootUIPad->SetTextureRect(64 * 7, 64 * 2, 64, 64);
			} else {
				shootUIPad->SetTextureRect(64 * 8, 64 * 2, 64, 64);
			}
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
			if (input.gamepad.IsPress(XINPUT_GAMEPAD_RIGHT_SHOULDER) || input.gamepad.IsPress(XINPUT_GAMEPAD_LEFT_SHOULDER)) {
				swapUIPad->SetTextureRect(64 * 3, 64 * 2, 64, 64);
			} else {
				swapUIPad->SetTextureRect(64 * 4, 64 * 2, 64, 64);
			}
			render.DrawSprite(swapUIPad.get());
		} else {
			render.DrawSprite(swapUIKey.get());
		}
		render.DrawSprite(equipment2_);
		render.DrawSprite(ammo2_.get());
	}
}

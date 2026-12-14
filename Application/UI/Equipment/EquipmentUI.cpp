#include "EquipmentUI.h"
#include "Objects/Character/Player/Player.h"
#include "Objects/Weapon/Weapon.h"
#include "Controller.h"
#include "UI/Icons/ControlIcons.h"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace {
	// 速く動いて、ゆっくり止まる(0..1)
	float EaseOutCubic(float t) {
		const float u = 1.0f - t;
		return 1.0f - u * u * u;
	}

	Vector2 LerpVector2(const Vector2& a, const Vector2& b, float t) {
		return a + (b - a) * t;
	}

	Vector4 LerpVector4(const Vector4& a, const Vector4& b, float t) {
		return {
			a.x + (b.x - a.x) * t,
			a.y + (b.y - a.y) * t,
			a.z + (b.z - a.z) * t,
			a.w + (b.w - a.w) * t
		};
	}
}

Vector4 EquipmentUI::RarityIconColor(Rarity rarity) {
	switch (rarity) {
	case Rarity::Rare:		return { 0.1f,0.1f,0.7f,1.0f };
	case Rarity::Epic:		return { 0.8f,0.1f,0.8f,1.0f };
	case Rarity::Legendary:	return { 1.0f,0.8f,0.0f,1.0f };
	default:				return { 0.5f,0.5f,0.5f,1.0f };
	}
}

void EquipmentUI::Initialize(Player* player) {
	player_ = player;

	auto& ctx = GameContext::GetInstance();
	auto& asset = ctx.Asset();

	equipment_ = std::make_unique<WeaponIconSprite>();
	equipment_->SetSize(kMainWeaponUIData.size);
	equipment_->SetPosition(kMainWeaponUIData.pos);
	equipment2_ = std::make_unique<WeaponIconSprite>();
	equipment2_->SetSize(kSubWeaponUIData.size);
	equipment2_->SetPosition(kSubWeaponUIData.pos);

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

	// 持ち替え・拾ったときの光
	flash_ = asset.LoadSprite("Resources/Debug/White1x1.png");
	flash2_ = asset.LoadSprite("Resources/Debug/White1x1.png");

	// 始めから持っている武器では動かさない
	prevWeapon_ = player_->GetWeapon();
	prevSubWeapon_ = player_->GetSubWeapon();
	prevDryFireCount_ = player_->GetDryFireCount();
	mainRect_ = kMainWeaponUIData;
	subRect_ = kSubWeaponUIData;
}

void EquipmentUI::Update() {
	DetectWeaponChange();
	// 弾が足りないのに撃とうとした(回数が増えた)
	if (player_->GetDryFireCount() != prevDryFireCount_) {
		prevDryFireCount_ = player_->GetDryFireCount();
		dryFireTime_ = kDryFireTime;
	}
	UpdateAnimation(GameContext::GetInstance().GetDeltatime());

	// 動いている途中の位置・大きさに合わせる
	equipment_->SetPosition(mainRect_.pos);
	equipment_->SetSize(mainRect_.size);
	equipment2_->SetPosition(subRect_.pos);
	equipment2_->SetSize(subRect_.size);
	ammo_->SetPosition(mainRect_.pos);
	ammo2_->SetPosition(subRect_.pos);

	if (player_->GetWeapon() != nullptr) {
		// 所持武器レア度
		auto weapon = player_->GetWeapon();

		// 武器アイコン(枠にレア度の色を付ける)
		equipment_->SetWeapon(weapon->GetData());
		equipment_->SetColor(RarityIconColor(weapon->GetData().rarity));
		mainColor_ = RarityIconColor(weapon->GetData().rarity);

		auto weapon2 = player_->GetSubWeapon();
		if (weapon2 != nullptr) {
			// 二個目
			equipment2_->SetWeapon(weapon2->GetData());
			equipment2_->SetColor(RarityIconColor(weapon2->GetData().rarity));

			const float usedRate2 = 1.0f - weapon2->GetCharge() / weapon2->GetData().stats.maxCharge;
			ammo2_->SetSize({ subRect_.size.x * usedRate2, subRect_.size.y });
			ammo2_->SetColor(kAmmoColor);
		}

		const float usedRate = 1.0f - weapon->GetCharge() / weapon->GetData().stats.maxCharge;
		ammo_->SetSize({ mainRect_.size.x * usedRate, mainRect_.size.y });
		// 撃てないのに撃とうとした直後は赤くして、元の色へ戻す
		ammo_->SetColor(LerpVector4(kAmmoColor, kDryFireAmmoColor, dryFireTime_ / kDryFireTime));
	}
}

void EquipmentUI::DetectWeaponChange() {
	Weapon* weapon = player_->GetWeapon();
	Weapon* subWeapon = player_->GetSubWeapon();
	if (weapon == prevWeapon_ && subWeapon == prevSubWeapon_) { return; }

	// 武器の種類ではなく実体で比べる(同じ武器どうしでも、持ち替え・拾ったことが分かる)
	const bool isSwapped = prevWeapon_ && prevSubWeapon_ && weapon == prevSubWeapon_ && subWeapon == prevWeapon_;
	if (isSwapped) {
		// 2つのアイコンが、今いる所から相手の枠へ入れ替わる(絵もそのまま一緒に動く)
		std::swap(equipment_, equipment2_);
		StartMove(mainAnimation_, subRect_, kSwapTime, true);
		StartMove(subAnimation_, mainRect_, kSwapTime, false);
	} else {
		if (weapon != prevWeapon_ && weapon) {
			// 持っていた武器を手放して拾った(もう1つの武器はそのまま)なら、前のアイコンを落とす
			if (prevWeapon_ && subWeapon == prevSubWeapon_) {
				if (!dropped_) { dropped_ = std::make_unique<WeaponIconSprite>(); }
				std::swap(equipment_, dropped_);
				droppedColor_ = mainColor_;
				droppedFrom_ = mainRect_;
				droppedTime_ = kDropTime;
			}
			StartPopIn(mainAnimation_, kMainWeaponUIData);
		}
		if (subWeapon != prevSubWeapon_ && subWeapon) {
			StartPopIn(subAnimation_, kSubWeaponUIData);
		}
	}

	prevWeapon_ = weapon;
	prevSubWeapon_ = subWeapon;
}

void EquipmentUI::StartMove(SlotAnimation& anim, const SpriteData& from, float duration, bool isFlashOnArrive) {
	anim.from = from;
	anim.time = duration;
	anim.duration = duration;
	anim.isFlashOnArrive = isFlashOnArrive;
	anim.flashTime = 0.0f;
}

void EquipmentUI::StartPopIn(SlotAnimation& anim, const SpriteData& slot) {
	// 枠の中心のまま、少し大きくした所から始める
	const Vector2 size = slot.size * kPopInScale;
	const Vector2 pos = slot.pos - (size - slot.size) * 0.5f;
	StartMove(anim, { pos, size }, kPopInTime, false);
	anim.flashTime = kFlashTime;
}

EquipmentUI::SpriteData EquipmentUI::CurrentRect(const SlotAnimation& anim, const SpriteData& slot) {
	if (anim.time <= 0.0f) { return slot; }
	const float t = EaseOutCubic(1.0f - anim.time / anim.duration);
	return { LerpVector2(anim.from.pos, slot.pos, t), LerpVector2(anim.from.size, slot.size, t) };
}

void EquipmentUI::UpdateAnimation(float deltaTime) {
	for (SlotAnimation* anim : { &mainAnimation_, &subAnimation_ }) {
		if (anim->time > 0.0f) {
			anim->time = (std::max)(anim->time - deltaTime, 0.0f);
			// 枠に着いたら光らせる
			if (anim->time <= 0.0f && anim->isFlashOnArrive) {
				anim->isFlashOnArrive = false;
				anim->flashTime = kFlashTime;
			}
		}
		anim->flashTime = (std::max)(anim->flashTime - deltaTime, 0.0f);
	}
	mainRect_ = CurrentRect(mainAnimation_, kMainWeaponUIData);
	// 撃てないのに撃とうとしたら、左右に震えて止まる
	if (dryFireTime_ > 0.0f) {
		dryFireTime_ = (std::max)(dryFireTime_ - deltaTime, 0.0f);
		const float remainRate = dryFireTime_ / kDryFireTime;
		const float wave = std::sin((1.0f - remainRate) * kDryFireShakeCount * std::numbers::pi_v<float> * 2.0f);
		mainRect_.pos.x += kDryFireShakeWidth * remainRate * wave;
	}
	subRect_ = CurrentRect(subAnimation_, kSubWeaponUIData);

	// 光(アイコンに重ねる白。だんだん消える)
	flash_->SetPosition(mainRect_.pos);
	flash_->SetSize(mainRect_.size);
	flash_->SetColor({ 1.0f, 1.0f, 1.0f, kFlashAlpha * mainAnimation_.flashTime / kFlashTime });
	flash2_->SetPosition(subRect_.pos);
	flash2_->SetSize(subRect_.size);
	flash2_->SetColor({ 1.0f, 1.0f, 1.0f, kFlashAlpha * subAnimation_.flashTime / kFlashTime });

	// 手放した武器のアイコン(右下へ滑りながら、小さく薄くなる)
	if (droppedTime_ > 0.0f) {
		droppedTime_ = (std::max)(droppedTime_ - deltaTime, 0.0f);
		const float rate = 1.0f - droppedTime_ / kDropTime;
		const float t = EaseOutCubic(rate);
		const Vector2 size = droppedFrom_.size * (1.0f + (kDropScale - 1.0f) * t);
		// 中心を保ったまま縮めて、滑らせる
		const Vector2 pos = droppedFrom_.pos + (droppedFrom_.size - size) * 0.5f + kDropOffset * t;
		dropped_->SetPosition(pos);
		dropped_->SetSize(size);
		dropped_->SetColor({ droppedColor_.x, droppedColor_.y, droppedColor_.z, droppedColor_.w * (1.0f - rate) });
	}
}

void EquipmentUI::Draw() {
	auto& ctx = GameContext::GetInstance();
	auto& input = ctx.Input();
	auto& render = ctx.Render();

	// 手放した武器(いちばん奥)
	if (droppedTime_ > 0.0f && dropped_) {
		dropped_->Draw();
	}

	// もう1つの武器(持ち替えで大きい枠の上を通るので、持っている武器より先に描く)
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
		equipment2_->Draw();
		render.DrawSprite(ammo2_.get());
		if (subAnimation_.flashTime > 0.0f) {
			render.DrawSprite(flash2_.get());
		}
	}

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
		equipment_->Draw();
		render.DrawSprite(ammo_.get());
		if (mainAnimation_.flashTime > 0.0f) {
			render.DrawSprite(flash_.get());
		}
	}
}

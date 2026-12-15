#include "WorldWeapon.h"
#include "RunRandom/RunRandom.h"
#include <numbers>

WorldWeapon::WorldWeapon(std::unique_ptr<Weapon> weapon, Vector3 pos, bool isForSale) :
	// 基底クラスは weapon を受け取る前に作られるので、ここではまだ weapon を読める
	WorldItem(pos, weapon ? weapon->GetData().rarity : Rarity::None, isForSale),
	weapon_(std::move(weapon)) {

	weapon_->GetModel()->SetTranslate(pos);

	if (weapon_ && weapon_->GetData().name == "Spellbook") {
	} else {
		weapon_->GetModel()->SetRotate({ 0,std::numbers::pi_v<float> / 2.0f,0 });
	}

	if (isForSale_) {
		price_ = int(price_ * RunRandom::Get().Float(RandomStream::Loot, valueRangeMin_, valueRangeMax_));
	}
}

std::unique_ptr<Weapon> WorldWeapon::GetWeapon() {
	return std::move(weapon_);
}

const WeaponData& WorldWeapon::GetWeaponData() {
	return weapon_->GetData();
}

void WorldWeapon::Update() {
	Model* model = weapon_->GetModel();
	Model* shadow = weapon_->GetShadowModel();
	model->SetTranslate({ position_.x, 0.5f, position_.y });
	shadow->SetTranslate({ position_.x, 0.5f, position_.y });
	shadow->SetRotate(model->GetTransform().rotate);
}

void WorldWeapon::Draw() {
	auto& ctx = GameContext::GetInstance();
	auto& render = ctx.Render();

	render.DrawModel(weapon_->GetModel());
}

void WorldWeapon::OnPickup(Player* player) {
	if (isForSale_) {
		Wallet& wallet = player->GetWallet();
		if (!wallet.Pay(price_)) {
			// 所持金不足
			return;
		}
	}

	// プレイヤーに持たせる
	player->SetWeapon(this->GetWeapon());

	// ワールド上からはなくなる
	isDead_ = true;
}

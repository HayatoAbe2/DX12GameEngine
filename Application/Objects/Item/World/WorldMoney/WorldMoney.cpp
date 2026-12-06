#include "WorldMoney.h"
#include <algorithm>
#include <cmath>
#include <numbers>

WorldMoney::WorldMoney(Vector3 pos, int amount) :
	WorldItem(pos, Rarity::None) {

	money_ = amount;
	canInteract_ = false;
	canAutoGet_ = true;
	// 敵を倒したらすぐ(少し跳ねてから)吸い寄せる
	attractAnytime_ = true;
	attractDelay_ = kHopTime;

	// コインのモデルはここで生成
	auto& ctx = GameContext::GetInstance();
	auto& asset = ctx.Asset();
	model_ = asset.LoadModel("Resources/Images/Items", "Coin.glb");
	model_->SetTranslate(pos);
	for (auto& mat : model_->GetMaterials()) {
		auto data = mat->GetData();
		data.color = { 0.8f,0.8f,0,1 };
		mat->SetData(data);
	}
	model_->SetLightingGroup(LightingGroup::Character); // 暗い中でも見えるように
}

void WorldMoney::Update() {
	// 出現直後は小さく跳ねる(その間は吸い寄せない)
	float height = 0.5f;
	if (attractDelay_ > 0.0f) {
		attractDelay_ -= GameContext::GetInstance().GetDeltatime();
		float t = 1.0f - (std::max)(attractDelay_, 0.0f) / kHopTime; // 0→1
		height += std::sin(t * std::numbers::pi_v<float>) * kHopHeight;
	}
	model_->SetTranslate({ position_.x, height, position_.y });
	model_->SetRotate(model_->GetTransform().rotate + Vector3(0, 0.05f, 0));
}

void WorldMoney::Draw() {
	auto& ctx = GameContext::GetInstance();
	auto& render = ctx.Render();

	render.DrawModel(model_.get());
}

void WorldMoney::OnPickup(Player* player) {
	// 所持金追加
	player->GetWallet().Add(money_);

	// 取得音
	GameContext::GetInstance().Audio().SoundPlay(kPickupSound, false, kPickupVolume, kPickupSpeed);

	// ワールド上からはなくなる
	isDead_ = true;

}

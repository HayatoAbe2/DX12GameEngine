#include "WorldHeal.h"
#include "Effect/EffectManager.h"
#include "Map/Room/RoomData.h"
#include <algorithm>
#include <cmath>
#include <numbers>

WorldHeal::WorldHeal(Vector3 pos) :
	WorldItem(pos, Rarity::None) {

	canInteract_ = false;
	canAutoGet_ = true;
	// お金と同じく、少し跳ねてから吸い寄せる
	attractAnytime_ = true;
	attractDelay_ = kHopTime;

	auto& ctx = GameContext::GetInstance();
	auto& asset = ctx.Asset();
	model_ = asset.LoadModel("Resources/Models/Heal", "Heart.obj");
	model_->SetTranslate(pos);
	for (auto& mat : model_->GetMaterials()) {
		auto data = mat->GetData();
		data.color = EffectManager::kHealColor;
		mat->SetData(data);
	}
	model_->SetLightingGroup(LightingGroup::Character); // 暗い中でも見えるように
}

void WorldHeal::Update() {
	// 出現直後は小さく跳ねる(その間は吸い寄せない)
	float height = kBaseHeight;
	if (attractDelay_ > 0.0f) {
		attractDelay_ -= GameContext::GetInstance().GetDeltatime();
		float t = 1.0f - (std::max)(attractDelay_, 0.0f) / kHopTime; // 0→1
		height += std::sin(t * std::numbers::pi_v<float>) * kHopHeight;
	}
	model_->SetTranslate({ position_.x, height, position_.y });
	model_->SetRotate(model_->GetTransform().rotate + Vector3(0, kRotateSpeed, 0));
}

void WorldHeal::Draw() {
	GameContext::GetInstance().Render().DrawModel(model_.get());
}

void WorldHeal::OnPickup(Player* player) {
	// 最大HPの一定割合を回復(最大HPは超えない)
	player->Heal(int(std::lround(player->GetMaxHP() * kHealRewardRate)));

	// ワールド上からはなくなる
	isDead_ = true;
}

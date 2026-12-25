#include "WorldPassive.h"
#include "RunRandom/RunRandom.h"
#include "Objects/Item/Passive/PassiveCatalog.h"

WorldPassive::WorldPassive(std::unique_ptr<Passive> passive, Vector3 pos, Rarity rarity, bool isForSale) :
	WorldItem(pos, rarity, isForSale),
	passive_(std::move(passive)) {

	if (isForSale_) {
		price_ = int(price_ * RunRandom::Get().Float(RandomStream::Loot, valueRangeMin_, valueRangeMax_));
	}
}

std::unique_ptr<Passive> WorldPassive::GetPassiveItem() {
	return std::move(passive_);
}

void WorldPassive::RefreshData() {
	if (!passive_) { return; }
	if (auto data = PassiveCatalog::Find(passive_->GetData().key)) { passive_->SetData(std::move(data)); }
}

void WorldPassive::Update() {
}

void WorldPassive::DrawTransparent() {
	Sprite* sprite = passive_->GetSprite();
	auto& ctx = GameContext::GetInstance();
	auto& render = ctx.Render();
	auto camera = render.GetCamera();

	// スクリーン変換
	Vector4 clipPos = TransformVector(Vector4(position_.x, 0.5f, position_.y, 1.0f), (camera->viewMatrix_ * camera->projectionMatrix_));

	Vector3 ndc;
	ndc.x = clipPos.x / clipPos.w;
	ndc.y = clipPos.y / clipPos.w;
	ndc.z = clipPos.z / clipPos.w;

	Vector2 pos = ctx.NdcToUI({ ndc.x, ndc.y });

	// アイコン
	sprite->SetPosition(pos);
	render.DrawSprite(sprite);

	WorldItem::DrawTransparent();
}

void WorldPassive::DrawDescription() {
	if (!passive_->HasDescription()) { return; }
	passive_->SetDescriptionPosition(passive_->GetSprite()->GetPosition() + kDescriptionOffset);
	passive_->DrawDescription();
}

void WorldPassive::OnPickup(Player* player) {
	if (isForSale_) {
		Wallet& wallet = player->GetWallet();
		if (!wallet.Pay(price_)) {
			// 所持金不足
			return;
		}
	}

	player->AddPassive(std::move(passive_));

	// ワールド上からはなくなる
	isDead_ = true;
}

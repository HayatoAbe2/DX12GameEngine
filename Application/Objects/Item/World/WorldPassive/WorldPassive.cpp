#include "WorldPassive.h"
#include "Objects/Item/Passive/PassiveCatalog.h"

WorldPassive::WorldPassive(std::unique_ptr<Passive> passive, Vector3 pos, Rarity rarity) :
	WorldItem(pos, rarity),
	passive_(std::move(passive)) {

	auto& asset = GameContext::GetInstance().Asset();
	icon_ = asset.CreatePrimitive(asset.CreateMaterial(passive_->GetIconTexture()), PrimitiveShape::Plane);
	icon_->GetMaterial()->SwitchLighting(false);
}

std::unique_ptr<Passive> WorldPassive::GetPassiveItem() {
	return std::move(passive_);
}

void WorldPassive::RefreshData() {
	if (!passive_) { return; }
	if (auto data = PassiveCatalog::Find(passive_->GetData().key)) {
		passive_->SetData(std::move(data));
		icon_->GetMaterial()->SetTexture(passive_->GetIconTexture());
	}
}

void WorldPassive::Update() {
}

void WorldPassive::DrawBillboard() {
	auto& render = GameContext::GetInstance().Render();

	// 見下ろしのカメラと同じ向きにして、つぶれずに見えるようにする
	icon_->transform_.scale = { kIconSize, kIconSize, 1.0f };
	icon_->transform_.rotate = render.GetCamera()->transform_.rotate;
	icon_->transform_.translate = IconPosition();
	render.DrawPrimitive(icon_.get(), BlendMode::Normal);
}

void WorldPassive::DrawDescription() {
	if (!passive_->HasDescription()) { return; }

	// アイコンの画面上の位置に合わせる
	auto& ctx = GameContext::GetInstance();
	const Vector3 ndc = ctx.Render().GetCamera()->WorldToNdc(IconPosition());
	passive_->SetDescriptionPosition(ctx.NdcToUI({ ndc.x, ndc.y }) + kDescriptionOffset);
	passive_->DrawDescription();
}

void WorldPassive::OnPickup(Player* player) {
	player->AddPassive(std::move(passive_));

	// ワールド上からはなくなる
	isDead_ = true;
}

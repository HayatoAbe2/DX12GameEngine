#include "WorldPassiveChoice.h"
#include "Objects/Item/ItemManager.h"
#include "RunRandom/RunRandom.h"
#include <algorithm>
#include <format>

WorldPassiveChoice::WorldPassiveChoice(Vector3 pos, ItemManager* itemManager) :
	WorldItem(pos, Rarity::Rare, true),
	itemManager_(itemManager) {

	auto& asset = GameContext::GetInstance().Asset();
	icon_ = asset.CreatePrimitive(asset.CreateMaterial(asset.LoadTexture(kIconTexture)), PrimitiveShape::Plane);
	icon_->GetMaterial()->SwitchLighting(false);
	auto material = icon_->GetMaterial()->GetData();
	material.color = kIconColor;
	icon_->GetMaterial()->SetData(material);

	background_ = asset.LoadSprite("Resources/Debug/white1x1.png");
	background_->SetPivot({ 0.5f, 0.5f });
	background_->SetColor(kBackgroundColor);

	description_ = std::format("買うと、{}つの中から1つ選べる", ItemManager::kPassiveChoiceCount);

	price_ = int(price_ * RunRandom::Get().Float(RandomStream::Loot, valueRangeMin_, valueRangeMax_));
}

void WorldPassiveChoice::DrawBillboard() {
	auto& render = GameContext::GetInstance().Render();

	// 見下ろしのカメラと同じ向きにして、つぶれずに見えるようにする
	icon_->transform_.scale = { kIconSize, kIconSize, 1.0f };
	icon_->transform_.rotate = render.GetCamera()->transform_.rotate;
	icon_->transform_.translate = IconPosition();
	render.DrawPrimitive(icon_.get(), BlendMode::Normal);
}

void WorldPassiveChoice::DrawDescription() {
	auto& ctx = GameContext::GetInstance();
	auto& render = ctx.Render();

	TextStyle nameStyle;
	nameStyle.size = kNameFontSize;
	nameStyle.color = kNameColor;
	TextStyle style;
	style.size = kDescriptionFontSize;
	const Vector2 nameSize = render.MeasureString(kName, nameStyle);
	const Vector2 descriptionSize = render.MeasureString(description_, style);
	const Vector2 block = { (std::max)(nameSize.x, descriptionSize.x), nameSize.y + kNameGap + descriptionSize.y };

	// アイコンの画面上の位置に合わせる
	const Vector3 ndc = render.GetCamera()->WorldToNdc(IconPosition());
	const Vector2 center = ctx.NdcToUI({ ndc.x, ndc.y }) + kDescriptionOffset;

	background_->SetPosition(center);
	background_->SetSize(block + kBackgroundPadding * 2.0f);
	render.DrawSprite(background_.get());

	const float top = center.y - block.y * 0.5f;
	render.DrawString(kName, { center.x - nameSize.x * 0.5f, top }, nameStyle);
	render.DrawString(description_, { center.x - descriptionSize.x * 0.5f, top + nameSize.y + kNameGap }, style);
}

void WorldPassiveChoice::OnPickup(Player* player) {
	// 選べるものが残っていなければ、お金を取らない
	if (!itemManager_->CanOfferPassives(*player)) { return; }
	// 所持金不足
	if (!player->GetWallet().Pay(price_)) { return; }

	itemManager_->OfferPassives(*player);

	// ワールド上からはなくなる
	isDead_ = true;
}

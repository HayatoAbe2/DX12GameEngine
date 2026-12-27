#include "WorldItem.h"
#include "GameCommon.h"
#include "UI/UISettings.h"
#include "UI/Icons/UIIcons.h"

WorldItem::WorldItem(Vector3 pos, Rarity rarity, std::optional<int> price) {
	position_ = ToXZ(pos);
	rarity_ = rarity;

	if (rarity == Rarity::None) return;

	auto& ctx = GameContext::GetInstance();
	auto& light = ctx.Light();
	auto& asset = ctx.Asset();

	// アイテム強調ライトの追加
	if (rarity_ > Rarity::None) {
		lightIndex_ = light.AddPointLight();
		if (lightIndex_ >= 0) {
			auto& pointLight = light.GetPointLight(lightIndex_);
			pointLight.position = pos;
			pointLight.intensity = 1.0f;
			pointLight.radius = 3.0f;
			// 光の柱と同じレア度の色
			pointLight.color = UIIcons::RarityColor(rarity);
		}
	}

	isForSale_ = price.has_value();

	// 光の柱(レア度の色)
	beacon_ = std::make_unique<ItemBeacon>(Vector3{ position_.x, 0.0f, position_.y }, UIIcons::RarityColor(rarity_), isForSale_);

	if (isForSale_) {
		price_ = *price;

		coinIcon_ = asset.LoadSprite("Resources/Images/Items/Coin.png");
		coinIcon_->SetSize({ iconSize_, iconSize_ });
		coinIcon_->SetPivot({ 0.5f,0.5f });

		for (int i = 0; i < numbers_.size(); ++i) {
			numbers_[i] = asset.LoadSprite("Resources/Images/Text/Numbers.png");
			numbers_[i]->SetSize({ digitSize_, digitSize_ });
			numbers_[i]->SetPivot({ 0.5f,0.5f });
		}
	}
}

WorldItem::~WorldItem() {
	auto& ctx = GameContext::GetInstance();
	auto& light = ctx.Light();

	if (rarity_ > Rarity::None && lightIndex_ >= 0) {
		light.RemovePointLight(lightIndex_);
	}
}

void WorldItem::Update() {

}

void WorldItem::UpdateBeacon(const Vector2& playerPos) {
	if (!beacon_) { return; }
	beacon_->SetPosition({ position_.x, 0.0f, position_.y });
	beacon_->Update(playerPos);
}

void WorldItem::DrawBeacon() {
	if (beacon_) {
		beacon_->Draw();
	}
}

void WorldItem::Draw() {
}

void WorldItem::DrawBillboard() {
}

void WorldItem::DrawTransparent() {
	// 値段(UIを消しているときは出さない)
	if (isForSale_ && UISettings::ShowUI()) {
		auto& ctx = GameContext::GetInstance();
		auto& render = ctx.Render();
		auto camera = render.GetCamera();

		// スクリーン変換
		Vector4 clipPos = TransformVector(Vector4(position_.x, 0.5f, position_.y + valueOffsetY_, 1.0f), (camera->viewMatrix_ * camera->projectionMatrix_));

		Vector3 ndc;
		ndc.x = clipPos.x / clipPos.w;
		ndc.y = clipPos.y / clipPos.w;
		ndc.z = clipPos.z / clipPos.w;

		Vector2 pos = ctx.NdcToUI({ ndc.x, ndc.y });

		int price = price_;

		// 桁数
		int digitCount = 1;
		int temp = price;
		while (temp >= 10) {
			temp /= 10;
			digitCount++;
		}
		float totalWidth = numSpacing_ * (digitCount + 1);

		// 左端
		float left = pos.x - totalWidth * 0.5f;

		// アイコン
		coinIcon_->SetPosition({ left, pos.y });
		render.DrawSprite(coinIcon_.get());

		// 数字開始位置
		float numberX = left + numSpacing_;

		for (int i = 0; i < digitCount; ++i) {
			int digit = price % 10;
			price /= 10;

			numbers_[i]->SetPosition({ left + numSpacing_ * (digitCount - i), pos.y });
			numbers_[i]->SetTextureRect(digitWidth_ * digit, 0, digitWidth_, digitWidth_);
			render.DrawSprite(numbers_[i].get());
		}
	}
}

void WorldItem::MoveToPlayer(Vector2 pos) {
	position_ += Normalize(pos - position_) * moveSpeed_;
	moveSpeed_ += 0.001f;
}

void WorldItem::Erase() {
	auto& ctx = GameContext::GetInstance();
	auto& light = ctx.Light();

	// 落ちているアイテムの削除
	isDead_ = true;
}

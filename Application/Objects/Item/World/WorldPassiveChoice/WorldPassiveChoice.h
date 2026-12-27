#pragma once
#include "Objects/Item/World/WorldItem.h"
#include <string>

class ItemManager;

/// <summary>
/// ショップで売っているパッシブ(中身は買ってから選ぶ)
/// 買うと、ItemManager が選択肢を用意する
/// </summary>
class WorldPassiveChoice : public WorldItem {
public:
	WorldPassiveChoice(Vector3 pos, int price, ItemManager* itemManager);

	// アイコンの描画(カメラに向けた板ポリ)
	void DrawBillboard() override;
	// 説明の描画
	void DrawDescription();

	void OnPickup(Player* player) override;

private:
	// アイコンの中心(ワールド座標)
	Vector3 IconPosition() const { return { position_.x, kIconHeight, position_.y }; }

	ItemManager* itemManager_ = nullptr;
	std::unique_ptr<Primitive> icon_ = nullptr;
	std::unique_ptr<Sprite> background_ = nullptr;	// 説明の背景
	std::string description_;

	static constexpr const char* kName = "パッシブジェム";
	static constexpr const char* kIconTexture = "Resources/Images/UI/Icons/item.png";

	// アイコンの板ポリ
	static constexpr float kIconSize = 1.3f;
	static constexpr float kIconHeight = 0.6f;	// 中心の高さ(下端が床に埋まらない高さ)
	static constexpr Vector4 kIconColor = { 0.75f, 0.55f, 1.0f, 1.0f };

	// 説明(アイコンの画面上の位置からの、かたまりの中心)
	static constexpr Vector2 kDescriptionOffset = { 0.0f, 96.0f };
	static constexpr Vector2 kBackgroundPadding = { 22.0f, 3.0f };	// 文字の左右・上下の余白
	static constexpr float kNameFontSize = 28.0f;
	static constexpr float kDescriptionFontSize = 22.0f;
	static constexpr float kNameGap = 4.0f;		// 名前と説明の間
	static constexpr Vector4 kNameColor = { 0.75f, 0.55f, 1.0f, 1.0f };
	static constexpr Vector4 kBackgroundColor = { 0.0f, 0.0f, 0.0f, 0.5f };
};

#pragma once
#include "Objects/Item/Passive/Passive.h"
#include "Objects/Item/World/WorldItem.h"


/// <summary>
/// 落ちているパッシブアイテム(売り物は WorldPassiveChoice)
/// </summary>
class WorldPassive : public WorldItem {
public:
	// コンストラクタで所有権移転
	WorldPassive(std::unique_ptr<Passive> passive, Vector3 pos, Rarity rarity);

	std::unique_ptr<Passive> GetPassiveItem();
	// 読み直したデータにする(エディタで保存したとき)
	void RefreshData();

	void Update() override;
	// アイコンの描画(カメラに向けた板ポリ)
	void DrawBillboard() override;
	// 説明の描画
	void DrawDescription();

	void OnPickup(Player* player) override;
private:
	// 説明文位置
	const Vector2 kDescriptionOffset = { 0,96 }; // 名前+説明のかたまりの中心

	// アイコンの板ポリ
	static constexpr float kIconSize = 1.8f;	// 大きさ(通常のカメラで、およそ80px)
	static constexpr float kIconHeight = 0.6f;	// 中心の高さ(下端が床に埋まらない高さ)

	// アイコンの中心(ワールド座標)
	Vector3 IconPosition() const { return { position_.x, kIconHeight, position_.y }; }

	std::unique_ptr<Passive> passive_ = nullptr;
	std::unique_ptr<Primitive> icon_ = nullptr;
};


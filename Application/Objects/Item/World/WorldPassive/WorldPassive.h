#pragma once
#include "Objects/Item/Passive/Passive.h"
#include "Objects/Item/World/WorldItem.h"

#include "Objects/Item/Passive/Counter/Counter.h"
#include "Objects/Item/Passive/Lightning/Lightning.h"
#include "Objects/Item/Passive/Reload/ReloadBoost.h"
#include "Objects/Item/Passive/Heal/Heal.h"
#include "Objects/Item/Passive/ExtraAttack/ExtraAttack.h"

/// <summary>
/// 落ちているパッシブアイテム
/// </summary>
class WorldPassive : public WorldItem {
public:
	// コンストラクタで所有権移転
	WorldPassive(std::unique_ptr<Passive> passive, Vector3 pos, Rarity rarity, bool isForSale = false);

	std::unique_ptr<Passive> GetPassiveItem();

	void Update() override;
	// アイコン(スプライト)と値段の描画
	void DrawTransparent() override;
	// 説明の描画(DrawTransparentでアイコンの位置を決めた後に呼ぶ)
	void DrawDescription();

	void OnPickup(Player* player) override;
private:
	// 説明文位置
	const Vector2 kDescriptionOffset = { 0,96 }; // 名前+説明のかたまりの中心

	std::unique_ptr<Passive> passive_ = nullptr;
};


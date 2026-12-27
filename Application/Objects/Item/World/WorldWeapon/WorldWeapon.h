#pragma once
#include "Objects/Weapon/Weapon.h"
#include "Objects/Item/World/WorldItem.h"

/// <summary>
/// 落ちている武器
/// </summary>
class WorldWeapon : public WorldItem {
public:
	// コンストラクタで所有権移転
	// レア度(光の柱・ライトの色)は武器のデータのものを使う
	// price: 売り物のときの値段(std::nullopt なら売り物ではない)
	WorldWeapon(std::unique_ptr<Weapon> weapon, Vector3 pos, std::optional<int> price = std::nullopt);

	std::unique_ptr<Weapon> GetWeapon();
	const WeaponData& GetWeaponData();

	void Update() override;
	void Draw() override;
	void DrawSummary();

	void OnPickup(Player* player) override;
private:
	std::unique_ptr<Weapon> weapon_ = nullptr;
};


#pragma once
#include "GameCommon.h"
#include "Rarity.h"

class Player;

/// <summary>
/// 装備アイテムUI
/// </summary>
class EquipmentUI {
public:
	void Initialize(Player* player);
	void Update();
	void Draw();

private:
	struct SpriteData {
		Vector2 pos;
		Vector2 size;
	};

	Player* player_ = nullptr;

	Sprite* equipment_ = nullptr;
	Sprite* equipment2_ = nullptr;

	std::unique_ptr<Sprite> equipAssaultRifle_ = nullptr;
	std::unique_ptr<Sprite> equipPistol_ = nullptr;
	std::unique_ptr<Sprite> equipShotgun_ = nullptr;
	std::unique_ptr<Sprite> equipFireBall_ = nullptr;
	std::unique_ptr<Sprite> equipWavegun_ = nullptr;

	std::unique_ptr<Sprite> equipAssaultRifle2_ = nullptr;
	std::unique_ptr<Sprite> equipPistol2_ = nullptr;
	std::unique_ptr<Sprite> equipShotgun2_ = nullptr;
	std::unique_ptr<Sprite> equipFireBall2_ = nullptr;
	std::unique_ptr<Sprite> equipWavegun2_ = nullptr;

	std::unique_ptr<Sprite> ammo_ = nullptr;
	std::unique_ptr<Sprite> ammo2_ = nullptr;

	// 操作
	std::unique_ptr<Sprite> shootUIKey = nullptr;
	std::unique_ptr<Sprite> shootUIPad = nullptr;
	std::unique_ptr<Sprite> swapUIKey = nullptr;
	std::unique_ptr<Sprite> swapUIPad = nullptr;
	static constexpr SpriteData kShootUIData = { {1030, 620}, { 64,64 } };
	static constexpr SpriteData kSwapUIData = { {1110, 425}, { 50,50 } };

	// 武器アイコン(弾数の表示も同じ位置・大きさ)
	static constexpr SpriteData kMainWeaponUIData = { {1100, 530}, { 150,150 } };	// 持っている武器
	static constexpr SpriteData kSubWeaponUIData = { {1165, 433}, { 85,85 } };	// もう1つの武器
	static constexpr Vector4 kAmmoColor = { 1,1,1,0.5f };	// 撃った分を覆う色

	// レア度ごとの武器アイコンの色
	static Vector4 RarityIconColor(Rarity rarity);
	// 武器のモデル名からアイコンを選ぶ(main: 持っている武器用 / sub: もう1つの武器用)。見つからなければ current のまま
	Sprite* SelectIcon(const std::string& modelName, bool isMain, Sprite* current) const;

};


#pragma once
#include "UI/Equipment/EquipmentUI.h"
#include "UI/Money/MoneyUI.h"
#include "UI/NextRoom/NextRoomUI.h"
#include "UI/Passive/PassiveUI.h"
#include "UI/WeaponSummary/WeaponSummary.h"
#include "UI/DamagePopup/DamagePopupUI.h"
#include "Map/Room/RoomData.h"

class Player;
class FloorManager;
class ItemManager;

/// <summary>
/// UI描画
/// </summary>
class UIDrawer {
public:
	UIDrawer(Player* player, FloorManager* floorManager, ItemManager* itemManager);
	// 更新
	void Update();
	// 描画
	void Draw();

	// プレイヤーUI(所持アイテムなど)
	void UpdatePlayerUI();
	// ステージUI(進捗)
	void UpdateStageUI();

private:
	Player* player_;
	FloorManager* floorManager_;
	ItemManager* itemManager_;

	// 部屋数(右上)・武器名(右下)
	void DrawRoomCount();
	void DrawWeaponName();
	const float kScreenMargin = 16.0f;		// 右上の部屋数の、画面の端からの距離
	const float kRoomCountSize = 30.0f;
	const float kRoomLabelSize = 22.0f;
	const Vector2 kWeaponNameRightBottom = { 1250.0f, 712.0f }; // 武器名の右下(武器アイコンの右端にそろえる)
	const float kWeaponNameSize = 24.0f;

	struct SpriteData {
		Vector2 pos;
		Vector2 size;
	};

	// hp
	std::unique_ptr<Sprite> life_ = nullptr;
	std::unique_ptr<Sprite> damage_ = nullptr; // 減った分
	std::unique_ptr<Sprite> lifeBack_ = nullptr;
	std::unique_ptr<Sprite> lifeFrame_ = nullptr; // 枠

	// 画面の縁を赤くする(HPが少ないときに脈打つ・被弾したときに一瞬)
	std::unique_ptr<Sprite> lowHpVignette_ = nullptr;
	float vignetteAlpha_ = 0.0f;
	float vignetteTime_ = 0.0f;
	float hitFlash_ = 0.0f;		// 被弾したときの赤(1から0へ)
	float prevHp_ = -1.0f;
	const float kLowHpRate = 0.3f;		// HPがこの割合以下で脈打つ
	const float kHitFlashTime = 0.3f;	// 被弾したときの赤が消えるまで(秒)
	const float kHitFlashAlpha = 0.25f;	// 被弾したときの赤の濃さ
	const Vector2 kLifeBarPos = { 14, 44 };		// バーの左上
	const Vector2 kLifeBarSize = { 290, 36 };	// バーの大きさ
	const float kLifeFrameWidth = 4;			// 枠の太さ(HpFrame.pngに合わせる)
	const Vector2 kLifeTextPos = { 16, 6 };		// 「HP 現在/最大」の左上
	const float kLifeLabelSize = 22;
	const float kLifeValueSize = 30;
	float whiteLife_ = 0;
	float whiteGaugeSpeed_ = 0.5f;
	// 数値
	std::array<std::unique_ptr<Sprite>, 4> numbers_;

	std::unique_ptr<EquipmentUI> equipment_;
	// 弾数
	std::unique_ptr<Sprite> ammo_ = nullptr;
	std::unique_ptr<Sprite> magazine_ = nullptr;
	SpriteData ammoUIData_ = { {640,380}, {100,22} }; 

	std::unique_ptr<Sprite> dodgeControlKey_ = nullptr;
	std::unique_ptr<Sprite> dodgeControlPad_ = nullptr;
	SpriteData dodgeControlUIData_ = { {1110,360}, { 50, 50 } };
	std::unique_ptr<Sprite> dodge_ = nullptr;
	SpriteData dodgeUIData_ = { {1171,358}, { 80, 53.3f } };

	// 階数
	std::unique_ptr<Sprite> currentFloor_ = nullptr;
	SpriteData floorUIData_ = { {640,320}, { 212,32 } };

	std::unique_ptr<MoneyUI> money_;
	std::unique_ptr<NextRoomUI> nextRoom_;
	std::unique_ptr<PassiveUI> passive_;
	std::unique_ptr<WeaponSummaryUI> weaponSummary_;
};


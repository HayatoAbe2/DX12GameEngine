#pragma once
#include "UI/BossHpBar/BossHpBar.h"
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
class EnemyManager;

/// <summary>
/// UI描画
/// </summary>
class UIDrawer {
public:
	UIDrawer(Player* player, FloorManager* floorManager, ItemManager* itemManager, const EnemyManager* enemyManager);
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
	static constexpr float kScreenMargin = 16.0f;		// 右上の部屋数の、画面の端からの距離
	static constexpr float kRoomCountSize = 30.0f;
	static constexpr float kRoomLabelSize = 22.0f;
	static constexpr Vector2 kWeaponNameRightBottom = { 1250.0f, 712.0f }; // 武器名の右下(武器アイコンの右端にそろえる)
	static constexpr float kWeaponNameSize = 24.0f;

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
	static constexpr float kLowHpRate = 0.3f;		// HPがこの割合以下で脈打つ
	static constexpr float kHitFlashTime = 0.3f;	// 被弾したときの赤が消えるまで(秒)
	static constexpr float kHitFlashAlpha = 0.25f;	// 被弾したときの赤の濃さ
	// HPが少ないときの脈打ち(danger: 0 = kLowHpRate ちょうど, 1 = HP 0)
	static constexpr float kPulseSpeedBase = 4.0f;		// 脈打つ速さ(+ danger × kPulseSpeedDanger)
	static constexpr float kPulseSpeedDanger = 4.0f;
	static constexpr float kPulseAlphaBase = 0.35f;		// 濃さ(+ danger × kPulseAlphaDanger)
	static constexpr float kPulseAlphaDanger = 0.35f;
	static constexpr float kPulseMinRate = 0.6f;		// 脈の一番薄いときの濃さの割合
	static constexpr float kVignetteMinAlpha = 0.001f;	// これより薄ければ描かない
	static constexpr Vector2 kLifeBarPos = { 14, 44 };		// バーの左上
	static constexpr Vector2 kLifeBarSize = { 290, 36 };	// バーの大きさ
	static constexpr Vector2 kGaugeTextureSize = { 290, 68 };	// gauge.png の大きさ(ピクセル)
	static constexpr Vector4 kLifeBackColor = { 0.2f,0.2f,0.2f,1 };	// 減った部分の背景
	static constexpr float kLifeFrameWidth = 4;			// 枠の太さ(HpFrame.pngに合わせる)
	static constexpr Vector2 kLifeTextPos = { 16, 6 };		// 「HP 現在/最大」の左上
	static constexpr float kLifeLabelSize = 22;
	static constexpr float kLifeValueSize = 30;
	float whiteLife_ = 0;
	static constexpr float kWhiteGaugeSpeed = 0.5f;	// 減った分(白)が縮む速さ(HP/フレーム)
	// 数値
	std::array<std::unique_ptr<Sprite>, 4> numbers_;

	std::unique_ptr<EquipmentUI> equipment_;
	// 弾数
	std::unique_ptr<Sprite> ammo_ = nullptr;
	std::unique_ptr<Sprite> magazine_ = nullptr;
	static constexpr SpriteData kAmmoUIData = { {640,380}, {100,22} };

	std::unique_ptr<Sprite> dodgeControlKey_ = nullptr;
	std::unique_ptr<Sprite> dodgeControlPad_ = nullptr;
	static constexpr SpriteData kDodgeControlUIData = { {1110,360}, { 50, 50 } };
	std::unique_ptr<Sprite> dodge_ = nullptr;
	std::unique_ptr<Sprite> dodgeFill_ = nullptr;	// クールダウン中に、下から明るくしていく部分(dodge_ と同じ画像)
	static constexpr SpriteData kDodgeUIData = { {1171,358}, { 80, 53.3f } };
	// 回避のクールダウン中は、回避の表示を暗くして、残り時間に合わせて左から明るくする
	static constexpr Vector4 kDodgeCooldownColor = { 0.35f, 0.35f, 0.35f, 0.8f };
	static constexpr Vector4 kDodgeReadyColor = { 1.0f, 1.0f, 1.0f, 1.0f };

	// 階数
	std::unique_ptr<Sprite> currentFloor_ = nullptr;
	static constexpr SpriteData kFloorUIData = { {640,320}, { 212,32 } };

	std::unique_ptr<BossHpBar> bossHpBar_;
	std::unique_ptr<MoneyUI> money_;
	std::unique_ptr<NextRoomUI> nextRoom_;
	std::unique_ptr<PassiveUI> passive_;
	std::unique_ptr<WeaponSummaryUI> weaponSummary_;
};


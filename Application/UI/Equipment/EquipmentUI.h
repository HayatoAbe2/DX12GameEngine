#pragma once
#include "GameCommon.h"
#include "Rarity.h"
#include "UI/Icons/WeaponIcons.h"

class Player;
class Weapon;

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

	// 枠のアイコンの動き(持ち替え・拾ったとき)
	struct SlotAnimation {
		SpriteData from{};			// 動き始めの位置・大きさ(ここから枠へ動く)
		float time = 0.0f;			// 動きの残り時間(0なら枠に止まっている)
		float duration = 1.0f;		// 動きにかかる時間
		bool isFlashOnArrive = false;	// 枠に着いたら白く光らせる
		float flashTime = 0.0f;		// 光の残り時間
	};

	// 持っている武器が変わったかを調べて、動きを始める
	void DetectWeaponChange();
	// 動きを進めて、アイコン・弾数の表示の位置と大きさを決める
	void UpdateAnimation(float deltaTime);
	// from から枠へ動かす
	static void StartMove(SlotAnimation& anim, const SpriteData& from, float duration, bool isFlashOnArrive);
	// 少し大きい所から枠へ縮んで収まる(すぐ光る)
	static void StartPopIn(SlotAnimation& anim, const SpriteData& slot);
	// 動いている途中の位置・大きさ
	static SpriteData CurrentRect(const SlotAnimation& anim, const SpriteData& slot);

	Player* player_ = nullptr;

	// 武器アイコン(持っている武器 / もう1つの武器)
	std::unique_ptr<WeaponIconSprite> equipment_ = nullptr;
	std::unique_ptr<WeaponIconSprite> equipment2_ = nullptr;

	std::unique_ptr<Sprite> ammo_ = nullptr;
	std::unique_ptr<Sprite> ammo2_ = nullptr;

	// 持ち替え・拾ったときの動き
	Weapon* prevWeapon_ = nullptr;		// 前のフレームで持っていた武器
	Weapon* prevSubWeapon_ = nullptr;	// 前のフレームのもう1つの武器
	SlotAnimation mainAnimation_;
	SlotAnimation subAnimation_;
	SpriteData mainRect_{};		// 今の持っている武器のアイコンの位置・大きさ
	SpriteData subRect_{};		// 今のもう1つの武器のアイコンの位置・大きさ
	std::unique_ptr<Sprite> flash_ = nullptr;	// 持っている武器のアイコンを白く光らせる
	std::unique_ptr<Sprite> flash2_ = nullptr;	// もう1つの武器のアイコンを白く光らせる

	// 拾って手放した武器のアイコン(床へ落ちるように、右下へ滑りながら消える)
	std::unique_ptr<WeaponIconSprite> dropped_ = nullptr;
	Vector4 mainColor_ = { 1,1,1,1 };	// 今の持っている武器のアイコンの色(手放したときに使う)
	Vector4 droppedColor_{};
	SpriteData droppedFrom_{};
	float droppedTime_ = 0.0f;	// 残り時間(0なら表示しない)

	// 弾が足りないのに撃とうとしたとき(持っている武器のアイコンを震わせ、撃った分を赤くする)
	unsigned int prevDryFireCount_ = 0;	// 前のフレームまでに知らされた回数
	float dryFireTime_ = 0.0f;			// 残り時間(0なら演出なし)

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

	// ---- 持ち替え・拾ったときの動き ----
	static constexpr float kSwapTime = 0.22f;		// 持ち替えで2つのアイコンが入れ替わる時間(秒)
	static constexpr float kPopInTime = 0.25f;		// 拾った武器のアイコンが枠に収まる時間(秒)
	static constexpr float kPopInScale = 1.4f;		// 拾った武器のアイコンの、動き始めの大きさ(枠に対する倍率)
	static constexpr float kFlashTime = 0.25f;		// 白く光ってから消えるまでの時間(秒)
	static constexpr float kFlashAlpha = 0.75f;		// 光り始めの白さ(不透明度)
	static constexpr float kDropTime = 0.35f;		// 手放した武器のアイコンが消えるまでの時間(秒)
	static constexpr Vector2 kDropOffset = { 40.0f, 90.0f };	// 手放した武器のアイコンが滑っていく量
	static constexpr float kDropScale = 0.6f;		// 手放した武器のアイコンの、消えるときの大きさ(倍率)

	// ---- 弾が足りないのに撃とうとしたとき ----
	static constexpr float kDryFireTime = 0.3f;		// 震えて元に戻るまでの時間(秒)
	static constexpr float kDryFireShakeWidth = 8.0f;	// 震えの幅(左右。だんだん弱まる)
	static constexpr float kDryFireShakeCount = 3.0f;	// 震える回数(往復)
	static constexpr Vector4 kDryFireAmmoColor = { 1.0f, 0.15f, 0.15f, 0.7f };	// 撃った分を覆う四角を一瞬この色にする

	// レア度ごとの武器アイコンの色
	static Vector4 RarityIconColor(Rarity rarity);

};

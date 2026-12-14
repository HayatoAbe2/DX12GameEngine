#pragma once
#include "GameCommon.h"
#include "Rarity.h"
#include "Objects/Character/Player/Player.h"
#include "Effect/ItemBeacon/ItemBeacon.h"

/// <summary>
/// 落ちているアイテム
/// </summary>
class WorldItem {
public:
	WorldItem(Vector3 pos, Rarity rarity, bool isForSale = false);
	virtual ~WorldItem();

	virtual void Update();
	// 描画(不透明なモデル)
	virtual void Draw();
	// 透明なものの描画(アイコン・値段などのスプライト)。不透明なものをすべて描いた後に呼ぶ
	virtual void DrawTransparent();
	// 光の柱(落ちている場所を分かりやすくする。playerPos: 近いと薄くする)
	void UpdateBeacon(const Vector2& playerPos);
	// 光の柱の描画(アイコンなどのスプライトより先に描く)
	void DrawBeacon();

	// 取得されたとき
	virtual void OnPickup(Player* player) = 0;

	// プレイヤーに向かって移動(自動取得時)
	void MoveToPlayer(Vector2 pos);

	Vector2 GetPosition() const { return position_; }
	bool CanInteract() const { return canInteract_; }
	bool CanAutoGet() const { return canAutoGet_; }
	// 部屋のクリアを待たずにプレイヤーへ吸い寄せるか(出現の演出が終わってから)
	bool CanAttractAnytime() const { return attractAnytime_ && attractDelay_ <= 0.0f; }

	bool IsDead() const { return isDead_; }
	void Erase();

protected:
	Vector2 position_{};

	// ライトのインデックス
	int lightIndex_ = 0;

	// 光の柱(レア度のあるアイテムだけ)
	std::unique_ptr<ItemBeacon> beacon_;

	bool isDead_ = false;

	// レア度
	Rarity rarity_{};

	// インタラクト
	bool canInteract_ = true;

	// 触れたら自動取得
	bool canAutoGet_ = false;
	// 戦闘中でも吸い寄せる(お金など)
	bool attractAnytime_ = false;
	// 吸い寄せ始めるまでの時間(秒)
	float attractDelay_ = 0.0f;

	// 売り物フラグ
	bool isForSale_ = false;
	// 売値
	int price_ = 10;
	// スプライト
	std::unique_ptr<Sprite> coinIcon_;
	std::array<std::unique_ptr<Sprite>, 3> numbers_;
	float numSpacing_ = 27.0f;
	float digitSize_ = 32.0f;
	float iconSize_ = 32.0f;
	// 画像上の数字サイズ
	float digitWidth_ = 64.0f;

	// オフセット
	float valueOffsetY_ = -1.0f;

	float valueRangeMin_ = 0.85f;
	float valueRangeMax_ = 1.15f;

	float moveSpeed_ = 0.3f;
};


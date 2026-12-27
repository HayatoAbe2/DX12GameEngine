#pragma once
#include "GameCommon.h"
#include "Rarity.h"
#include "Objects/Character/Player/Player.h"
#include "Effect/ItemBeacon/ItemBeacon.h"
#include <optional>

/// <summary>
/// 落ちているアイテム
/// </summary>
class WorldItem {
public:
	// price: 売り物のときの値段(std::nullopt なら売り物ではない)
	WorldItem(Vector3 pos, Rarity rarity, std::optional<int> price = std::nullopt);
	virtual ~WorldItem();

	virtual void Update();
	// 描画(不透明なモデル)
	virtual void Draw();
	// マップ上に置く板ポリの描画(奥行きで隠れる)。不透明なものをすべて描いた後、弾より先に呼ぶ
	virtual void DrawBillboard();
	// 画面に貼るものの描画(値段などのスプライト)。いつも手前に出る
	virtual void DrawTransparent();
	// 光の柱(落ちている場所を分かりやすくする。playerPos: 近いと薄くする)
	void UpdateBeacon(const Vector2& playerPos);
	// 光の柱の描画(アイコンの板ポリより先に描く)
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
	int price_ = 0;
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

	float moveSpeed_ = 0.3f;
};


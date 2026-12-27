#pragma once
#include "Rarity.h"
#include "Objects/Item/ItemTag.h"
#include "Objects/Bullet/BulletChange.h"
#include "Objects/Weapon/Trait/BulletTrait.h"
#include "GameCommon.h"
#include <Timer/Timer.h>

// 複数弾
struct MultiShotParam {
	// 発射数
	int8_t count;

	// 拡散角度(度)
	float maxAngle;

	// 範囲内でランダムに飛ぶ
	bool random;
};
// 溜め
struct ChargeParam {
	// 最大までの時間
	float time;
	float currentTime = 0;

	// ダメージ上昇率
	float damage;

	bool charging = false;
};
// バースト射撃
struct BurstParam {
	// 連続射撃回数
	int count;
	int currentCount = 0;

	// 間隔
	float interval;
	Timer timer;

	// 方向
	Vector2 dir;
};

// 連射加速(撃ち続けるほど射撃間隔が短くなる)
struct RampUpParam {
	// 1発撃つたびに射撃間隔に掛ける割合(1未満で速くなる)
	float stepRate;
	// 射撃間隔の倍率の下限(これより速くならない)
	float minRate;
	// 撃つのをやめてから元の間隔に戻るまでの時間(秒)
	float resetTime;

	// ---- 撃っている間の状態 ----
	float currentRate = 1.0f;	// 今の射撃間隔の倍率
	float idleTime = 0.0f;		// 最後に撃ってからの時間(秒)
};

// 弓なりに飛ぶ弾の演出
struct AreaLobParam {
	// 放物線の頂点の高さ
	float height;
};

// 範囲攻撃の設置
struct AreaAttackParam {
	// 範囲の半径
	float radius;
	// 判定が出るまでの時間(秒)
	float delay;
	// 判定が出ている時間(秒)
	float duration;
	// 同じ相手に当たる間隔(秒)
	float hitInterval;
	// ターゲットがいないときに置く距離
	float offset;

	// 弓なりに飛ぶ弾(飛ぶ時間 = delay。なければ予告の輪だけ)
	std::optional<AreaLobParam> lob;
};

struct WeaponStats {
	// 減速率
	float weight;
	// 射撃クールダウン
	float shootCoolTime;
	// 最大チャージ(弾数)
	float maxCharge;
	// 1発分のチャージ時間
	float chargeTime;
	// ブレ(弾: 撃つ向きが左右にずれる最大の角度(度) / 設置攻撃: 置く位置が X・Z にずれる最大の距離)
	float spread = 0.0f;
};

// 弾のデータ
struct BulletData {
	// ダメージ
	float damage;
	// 弾の大きさ
	float radius;
	// 弾速
	float speed;
	// 弾の生存時間
	int lifeTime;
	// 与えるノックバック
	float knockback;

	// 属性(弾の性質)
	BulletTraits traits;
	// 飛んでいる間に起こる変化
	std::vector<BulletChange> changes;
	// 弾の色
	Vector4 color;

	// ログ用
	std::string source;	// 何による攻撃か(武器名・パッシブ名)
	std::string owner;	// 撃ったキャラ(敵の種類名)

	// パッシブの効果で出た弾か(パッシブが連鎖するかの判断に使う)
	bool isFromPassive = false;
};

// 特殊パラメータ
struct WeaponTrait {
	std::optional<MultiShotParam> multiShot;
	std::optional<ChargeParam> charge;
	std::optional<BurstParam> burst;
	std::optional<AreaAttackParam> areaAttack;
	std::optional<RampUpParam> rampUp;
};

// 強化などの変更
enum class ModifierStats {
	damage,
	size,
	knockback,
	coolTime,

	count
};

// 計算方法
struct ModifierValue {
	float add = 0;
	float multiply = 1;

	float time = 0;
	bool isPermanent = true;
};

// 武器モデルの補正(モデルごとに大きさ・向きが違うのを、ゲーム内で合わせる)
// 補正後のモデルは「前が +Z、持ち手が原点付近」になるようにする
struct WeaponModelOffset {
	float scale = 1.0f;			// 大きさの倍率
	Vector3 rotate = {};		// 回転(度。X→Y→Z)
	Vector3 translate = {};		// 位置のずれ(補正後の武器の座標)
	bool useMuzzle = false;		// 銃口を手で指定する(しなければ、補正後のモデルの +Z の先端)
	Vector3 muzzle = { 0.0f, 0.0f, 0.5f }; // 銃口(補正後の武器の座標。前が +Z)
	Vector3 color = { 1.0f, 1.0f, 1.0f };	// モデルの色に掛ける色(白ならモデルの色のまま)

	bool operator==(const WeaponModelOffset& o) const {
		return scale == o.scale && rotate == o.rotate && translate == o.translate &&
			useMuzzle == o.useMuzzle && muzzle == o.muzzle && color == o.color;
	}

	bool IsDefault() const {
		return scale == 1.0f && rotate.x == 0.0f && rotate.y == 0.0f && rotate.z == 0.0f &&
			translate.x == 0.0f && translate.y == 0.0f && translate.z == 0.0f && !useMuzzle && !HasColor();
	}

	// 色を変えているか
	bool HasColor() const { return color.x != 1.0f || color.y != 1.0f || color.z != 1.0f; }
};

struct WeaponData {
	std::string name;
	// 画面に出す名前(日本語)。空なら name を使う
	std::string displayName;
	std::string modelName;
	// モデルの補正
	WeaponModelOffset modelOffset;
	// 説明文(拾う前の概要に表示。改行は\n)
	std::string description;

	// 共通の基本ステータス
	WeaponStats stats;

	// 画面に出す名前
	const std::string& GetDisplayName() const { return displayName.empty() ? name : displayName; }

	// 種類ごとの特殊パラメータ
	WeaponTrait traits;

	// ステータス変化
	std::array<ModifierValue, size_t(ModifierStats::count)> modifiers;

	// 弾のデータ
	BulletData bullet;

	// レア度
	Rarity rarity;

	// 効果や特徴のタグ
	ItemTags tags;
};
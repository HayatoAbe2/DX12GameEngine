#pragma once
#include "Rarity.h"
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
// バースト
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

// 範囲攻撃の設置(弾を撃つ代わりに、ダメージ範囲を置く。ダメージ・色は弾のデータを使う)
struct AreaAttackParam {
	// 範囲の半径
	float radius;
	// 置いてから判定が出るまでの時間(秒)。この間は予告の輪を出す
	float delay;
	// 判定が出ている時間(秒)。0なら一瞬(爆発と同じ)
	float duration;
	// 判定が出ている間、同じ相手に続けて当たるまでの間隔(秒)
	float hitInterval;
	// ターゲットがいないときに置く、前方の距離
	float offset;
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
	// 弾の色
	Vector4 color;

	// ---- ログ用(データファイルには保存しない) ----
	std::string source;	// 何による攻撃か(武器名・パッシブ名)
	std::string owner;	// 撃ったキャラ(敵の種類名)
};

// 特殊パラメータ
struct WeaponTrait {
	std::optional<MultiShotParam> multiShot;
	std::optional<ChargeParam> charge;
	std::optional<BurstParam> burst;
	std::optional<AreaAttackParam> areaAttack;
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

	bool operator==(const WeaponModelOffset& o) const {
		return scale == o.scale && rotate == o.rotate && translate == o.translate &&
			useMuzzle == o.useMuzzle && muzzle == o.muzzle;
	}

	bool IsDefault() const {
		return scale == 1.0f && rotate.x == 0.0f && rotate.y == 0.0f && rotate.z == 0.0f &&
			translate.x == 0.0f && translate.y == 0.0f && translate.z == 0.0f && !useMuzzle;
	}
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
};
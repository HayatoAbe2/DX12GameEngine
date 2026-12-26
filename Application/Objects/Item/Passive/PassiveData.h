#pragma once
#include "Data/DataField.h"
#include "Objects/Item/ItemTag.h"
#include "Objects/Weapon/ShotModifier.h"
#include "Engine/Math/Vector4/Vector4.h"
#include <string>
#include <variant>
#include <vector>

// 調整できる値1つ分の情報(key は説明文の {名前} にも使う)
using PassiveField = DataField;

// ------------------------------------------------------------
// 常時発動
// ------------------------------------------------------------

// 控えの武器のリロード時間を変える
struct ReserveReloadEffect {
	static constexpr const char* kType = "reserveReload";
	static constexpr const char* kLabel = "控えの武器のリロード";
	float coolTimeRate = 0.5f;	// かかる時間の倍率(0.5なら半分の時間)

	template <class Self, class F>
	static void Fields(Self& self, F&& f) {
		f(PassiveField{ "coolTimeRate", "かかる時間の倍率", 0.05f, 5.0f, 0.01f, true }, self.coolTimeRate);
	}
};

// 攻撃が当たると、確率で炎上させる
struct IgniteEffect {
	static constexpr const char* kType = "ignite";
	static constexpr const char* kLabel = "攻撃に炎上の確率を足す";
	float chance = 0.1f;	// 通常の敵がちょうど燃える量の炎上を溜める確率(0~1)

	template <class Self, class F>
	static void Fields(Self& self, F&& f) {
		f(PassiveField{ "chance", "炎上させる確率(0~1)", 0.0f, 1.0f, 0.005f, true }, self.chance);
	}
};

// 撃つ攻撃を強くする
struct ShotBoostEffect {
	static constexpr const char* kType = "shotBoost";
	static constexpr const char* kLabel = "撃つ攻撃を強くする";
	ShotModifier shot;

	template <class Self, class F>
	static void Fields(Self& self, F&& f) { ShotModifier::Fields(self.shot, f); }
};

// 攻撃が当たると、確率で凍らせる
struct FreezeEffect {
	static constexpr const char* kType = "freeze";
	static constexpr const char* kLabel = "攻撃に凍結の確率を足す";
	float chance = 0.1f;	// 通常の敵がちょうど凍るスタック数を溜める確率(0~1)

	template <class Self, class F>
	static void Fields(Self& self, F&& f) {
		f(PassiveField{ "chance", "凍らせる確率(0~1)", 0.0f, 1.0f, 0.005f, true }, self.chance);
	}
};

// 炎上のダメージと時間を変える
struct BurnBoostEffect {
	static constexpr const char* kType = "burnBoost";
	static constexpr const char* kLabel = "炎上を強くする";
	float damageRate = 2.0f;
	float durationRate = 1.0f;

	template <class Self, class F>
	static void Fields(Self& self, F&& f) {
		f(PassiveField{ "burnDamageRate", "燃えるダメージの倍率", 0.0f, 20.0f, 0.01f, true }, self.damageRate);
		f(PassiveField{ "burnDurationRate", "燃える時間の倍率", 0.1f, 20.0f, 0.01f, true }, self.durationRate);
	}
};

// 状態異常の敵に与えるダメージを変える(倍率は重なる。燃えている敵なら anyRate × burningRate)
struct StatusDamageEffect {
	static constexpr const char* kType = "statusDamage";
	static constexpr const char* kLabel = "状態異常の敵へのダメージ";
	float anyRate = 1.0f;		// 炎上・凍結のどれかにかかっていれば掛かる(両方でも1回だけ)
	float burningRate = 1.0f;
	float frozenRate = 1.0f;

	template <class Self, class F>
	static void Fields(Self& self, F&& f) {
		f(PassiveField{ "statusRate", "状態異常の敵への倍率(種類を問わない)", 0.0f, 20.0f, 0.01f, true }, self.anyRate);
		f(PassiveField{ "burningRate", "燃えている敵への倍率", 0.0f, 20.0f, 0.01f, true }, self.burningRate);
		f(PassiveField{ "frozenRate", "凍っている敵への倍率", 0.0f, 20.0f, 0.01f, true }, self.frozenRate);
	}
};

using AlwaysEffect = std::variant<ReserveReloadEffect, IgniteEffect, ShotBoostEffect, FreezeEffect, BurnBoostEffect, StatusDamageEffect>;

// ------------------------------------------------------------
// 発動条件がある効果
// ------------------------------------------------------------

// 弾を円形に発射する
struct ShootEffect {
	static constexpr const char* kType = "shoot";
	static constexpr const char* kLabel = "弾を円形に発射";
	int count = 8;				// 弾の数
	float startAngle = 0.0f;	// 1発目の向き(度。0が右、90が上)
	float damage = 5.0f;
	float radius = 0.5f;		// 弾の大きさ
	float speed = 30.0f;		// 弾速
	int lifeTime = 60;			// 弾の寿命(フレーム)
	float knockback = 0.3f;
	Vector4 color = { 0.5f, 0.5f, 0.5f, 0.8f };

	template <class Self, class F>
	static void Fields(Self& self, F&& f) {
		f(PassiveField{ "count", "弾の数", 1.0f, 64.0f, 0.1f }, self.count);
		f(PassiveField{ "startAngle", "1発目の向き(度。0:右 90:上)", -360.0f, 360.0f, 1.0f }, self.startAngle);
		f(PassiveField{ "damage", "ダメージ(1発)", 0.0f, 1000.0f, 0.1f }, self.damage);
		f(PassiveField{ "radius", "弾の大きさ(半径)", 0.05f, 10.0f, 0.01f }, self.radius);
		f(PassiveField{ "speed", "弾速", 0.0f, 200.0f, 0.5f }, self.speed);
		f(PassiveField{ "lifeTime", "弾の寿命(フレーム)", 1.0f, 3600.0f, 1.0f }, self.lifeTime);
		f(PassiveField{ "knockback", "ノックバック", 0.0f, 10.0f, 0.01f }, self.knockback);
		f(PassiveField{ "color", "弾の色", 0.0f, 1.0f, 0.01f }, self.color);
	}
};

// HPを回復する
struct HealEffect {
	static constexpr const char* kType = "heal";
	static constexpr const char* kLabel = "HPを回復";
	int amount = 5;

	template <class Self, class F>
	static void Fields(Self& self, F&& f) {
		f(PassiveField{ "amount", "回復量", 1.0f, 1000.0f, 0.1f }, self.amount);
	}
};

// 周りの敵にダメージを与える
struct AreaDamageEffect {
	static constexpr const char* kType = "areaDamage";
	static constexpr const char* kLabel = "周りの敵にダメージ";
	float radius = 10.0f;	// 届く範囲
	float damage = 1.0f;
	float knockback = 0.1f;

	template <class Self, class F>
	static void Fields(Self& self, F&& f) {
		f(PassiveField{ "radius", "届く範囲(半径)", 0.1f, 100.0f, 0.1f }, self.radius);
		f(PassiveField{ "damage", "ダメージ", 0.0f, 1000.0f, 0.1f }, self.damage);
		f(PassiveField{ "knockback", "ノックバック", 0.0f, 10.0f, 0.01f }, self.knockback);
	}
};

// 爆発を起こす
struct BlastEffect {
	static constexpr const char* kType = "explode";
	static constexpr const char* kLabel = "爆発を起こす";
	float radius = 4.0f;
	float damage = 10.0f;
	float delay = 0.1f;		// 爆発するまでの時間(秒。連鎖が順に広がって見えるように)

	template <class Self, class F>
	static void Fields(Self& self, F&& f) {
		f(PassiveField{ "radius", "爆発の半径", 0.1f, 100.0f, 0.1f }, self.radius);
		f(PassiveField{ "damage", "ダメージ", 0.0f, 1000.0f, 0.1f }, self.damage);
		f(PassiveField{ "delay", "爆発するまでの時間(秒)", 0.0f, 10.0f, 0.01f }, self.delay);
	}
};

// しばらくの間、撃つ攻撃を強くする(効いている間にまた発動したら、時間を測り直す)
struct BuffEffect {
	static constexpr const char* kType = "buff";
	static constexpr const char* kLabel = "しばらく攻撃を強くする";
	float duration = 3.0f;	// 続く時間(秒)
	ShotModifier shot;

	template <class Self, class F>
	static void Fields(Self& self, F&& f) {
		f(PassiveField{ "duration", "続く時間(秒)", 0.1f, 600.0f, 0.1f }, self.duration);
		ShotModifier::Fields(self.shot, f);
	}
};

using TriggerEffect = std::variant<ShootEffect, HealEffect, AreaDamageEffect, BlastEffect, BuffEffect>;

// ------------------------------------------------------------
// 条件
// ------------------------------------------------------------

enum class PassiveTrigger {
	Hit,		// 攻撃を受けた(敵に触れたときのダメージは含まない)
	DealDamage,	// 敵にダメージを与えた
	Eliminate,	// 敵を倒した
	Dodge,		// 攻撃を回避した
	SwitchWeapon,	// 武器を持ち替えた(拾って入れ替わったときは含まない)
	Count
};

// 条件1つと、そのときに働く効果
struct PassiveRule {
	PassiveTrigger trigger = PassiveTrigger::Eliminate;
	float chance = 1.0f;	// 発動する確率(0~1)
	float interval = 0.0f;	// 発動してから、次に発動できるまでの時間(秒)
	// パッシブが出した弾・爆発などでも発動するか(「ダメージを与えた」「倒した」だけに関係する)
	bool chainFromPassive = false;
	std::vector<TriggerEffect> effects;
};

// アイテム構造体
struct PassiveData {
	std::string key;			// 識別名(jsonのキー)
	std::string name;			// 表示名
	std::string description;	// 説明(UTF-8、改行は\n)。{chance} のように書くと効果の値が入る
	std::string image;			// アイコン画像のファイル名(kPassiveImageDir の中)
	bool canAppear = true;		// 抽選で出るか
	ItemTags tags;				// 効果や特徴のタグ
	std::vector<AlwaysEffect> always;
	std::vector<PassiveRule> rules;
};

// アイコン画像の置き場所
inline constexpr const char* kPassiveImageDir = "Resources/Images/Items/";

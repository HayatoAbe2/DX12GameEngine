#pragma once
#include "Engine/Math/Vector4/Vector4.h"
#include <string>
#include <variant>
#include <vector>

// 調整できる値1つ分の情報
struct PassiveField {
	const char* key;	// jsonの名前(説明文の {名前} にも使う)
	const char* label;	// エディタの名前
	float min;
	float max;
	float speed;			// エディタでドラッグしたときに動く量
	bool isRate = false;	// 割合か(説明文では % で出す)
};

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

using AlwaysEffect = std::variant<ReserveReloadEffect, IgniteEffect>;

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

using TriggerEffect = std::variant<ShootEffect, HealEffect, AreaDamageEffect>;

// ------------------------------------------------------------
// 条件
// ------------------------------------------------------------

enum class PassiveTrigger {
	Hit,		// 攻撃を受けた(敵に触れたときのダメージは含まない)
	DealDamage,	// 敵にダメージを与えた
	Eliminate,	// 敵を倒した
	Dodge,		// 攻撃を回避した
	Count
};

// 条件1つと、そのときに働く効果
struct PassiveRule {
	PassiveTrigger trigger = PassiveTrigger::Eliminate;
	float chance = 1.0f;	// 発動する確率(0~1)
	float interval = 0.0f;	// 発動してから、次に発動できるまでの時間(秒)
	// パッシブが出した弾でも発動するか(「ダメージを与えた」「倒した」だけに関係する)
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
	std::vector<AlwaysEffect> always;
	std::vector<PassiveRule> rules;
};

// アイコン画像の置き場所
inline constexpr const char* kPassiveImageDir = "Resources/Images/Items/";

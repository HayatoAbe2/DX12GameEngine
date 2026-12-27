#pragma once
#include "Data/DataField.h"
#include "Objects/Character/Status/StatusStack.h"
#include <optional>

// 貫通
struct Piercing {
	// 回数
	int count;
	int current = 0;
	// 同じ敵に続けて当たるまでの間隔(秒)。別の敵にはすぐ当たる
	float hitInterval = 0.5f;
};

// 跳弾
struct Ricochet {
	// 回数
	int count;
	int current = 0;

	// 敵ヒット時反射
	bool onHitEnemy;

	// 敵に向かって反射
	bool toEnemy;
};

// 爆発
struct Explode {
	// 半径
	float radius;
	// 爆発ダメージ
	float damage;
};

// 軌道回転
struct Orbit {
	// 速度
	float speed;

	// 現在角度
	float angle = 0;

	// 半径
	float radius;
};

// 蛇行
struct Wave {
	// 振幅
	float amplitude;

	// 速度
	float speed;

	// 最大角度
	float maxAngle;

	// 現在時間
	float time = 0;
};

// 加速
struct Accel {
	// 加速量 /秒
	float rate;
};

// ブーメラン(前へ飛びながら遅くなり、止まったら撃った人へ戻ってくる)
struct Boomerang {
	// 止まって戻り始めるまでの距離
	float distance;
	// 戻るときの最高速度(1秒あたり)
	float returnSpeed;

	// ---- 飛んでいる間の状態 ----
	bool returning = false;	// 戻っている
	float speed = 0.0f;		// 今の速さ(1秒あたり)
};

// 追尾(飛びながら、近くの相手の方へ曲がる。壁の向こうの相手は狙わない)
struct Homing {
	float turnSpeed = 180.0f;	// 1秒に曲がれる角度(度)
	float range = 10.0f;		// 相手を見つける距離

	template <class Self, class F>
	static void Fields(Self& self, F&& f) {
		f(DataField{ "turnSpeed", "曲がる速さ(度/秒)", 0.0f, 3600.0f, 1.0f }, self.turnSpeed);
		f(DataField{ "range", "見つける距離", 0.0f, 100.0f, 0.1f }, self.range);
	}
};

// 光線(飛ばずに、撃った瞬間に壁まで届く。すべての相手を突き抜け、1本につき1回ずつ当たる)
struct Beam {
	float length = 15.0f;	// 届く距離

	template <class Self, class F>
	static void Fields(Self& self, F&& f) {
		f(DataField{ "length", "届く距離", 0.5f, 100.0f, 0.1f }, self.length);
	}
};

// 敵を引き寄せる(プレイヤーの弾だけ。動かない敵には効かず、強敵・ボスには効きにくい)
struct Pull {
	float radius = 5.0f;	// 届く範囲(半径)
	float speed = 6.0f;		// 引き寄せる速さ(1秒あたり)

	template <class Self, class F>
	static void Fields(Self& self, F&& f) {
		f(DataField{ "radius", "範囲(半径)", 0.1f, 50.0f, 0.05f }, self.radius);
		f(DataField{ "speed", "引き寄せる速さ", 0.0f, 50.0f, 0.1f }, self.speed);
	}
};

// 触れた相手の弾を消す(光線は消せない)
struct EraseBullet {
	int count = 10;			// 消せる数
	bool vanish = false;	// その数だけ消したら、自分も消えるか(1発なら相殺になる)
	int current = 0;		// 消した数

	template <class Self, class F>
	static void Fields(Self& self, F&& f) {
		f(DataField{ "count", "消せる数", 1.0f, 1000.0f, 0.1f }, self.count);
		f(DataField{ "vanish", "消しきったら自分も消える(相殺)", 0.0f, 1.0f, 1.0f }, self.vanish);
	}
};

// ヒット時減速
struct Slow {
	// 減速量(%)
	float rate;

	// 時間
	float time;
};

// 炎上の蓄積(当たるたびに相手の炎上ゲージに溜まり、満タンで炎上する)
struct Burn {
	// 1回当たったときに溜まる量(発動に必要な量は相手の種類で変わる。BurnTuning)
	float stack;
};

// 凍結(当たるたびに相手のスタックが溜まり、溜まるほど遅くなる。必要な数に届くと凍って動けなくなる)
struct Freeze {
	// 1回当たったときに溜まるスタック数(凍るのに必要な数は相手の種類で変わる。FreezeTuning)
	float stack;
};

// 電撃(当たった敵から、近くの敵へ次々に伝わる。プレイヤーの弾だけ)
struct Volt {
	float range = 5.0f;		// 次の敵まで伝わる距離
	float damage = 0.5f;	// ダメージ(弾の何倍か)
	int count = 3;			// 伝わる敵の数

	template <class Self, class F>
	static void Fields(Self& self, F&& f) {
		f(DataField{ "range", "伝わる距離", 0.0f, 50.0f, 0.05f }, self.range);
		f(DataField{ "damage", "ダメージ(弾の何倍か)", 0.0f, 10.0f, 0.01f }, self.damage);
		f(DataField{ "count", "伝わる敵の数", 1.0f, 50.0f, 0.1f }, self.count);
	}
};

// 移動の挙動
struct Move {
	std::optional<Orbit> orbit;
	std::optional<Wave> wave;
	std::optional<Accel> accel;
	std::optional<Boomerang> boomerang;
	std::optional<Homing> homing;
	std::optional<Beam> beam;
};

// 飛んでいる間、まわりに与える効果
struct Around {
	std::optional<Pull> pull;
	std::optional<EraseBullet> eraseBullet;
};

// 何かにヒット時
struct OnHitAnything {
	std::optional<Explode> explode;
};

// 壁ヒット時
struct OnHitWall {
	std::optional<Ricochet> ricochet;
};

// 相手のチームのキャラクターにヒット時(敵の弾なら、プレイヤーに当たったとき)
struct OnHitEnemy {
	std::optional<Piercing> piercing;
	std::optional<Slow> slow;
	std::optional<Burn> burn;
	std::optional<Freeze> freeze;
	std::optional<Volt> volt;

	// 溜める状態異常をまとめる(爆発・範囲攻撃にも同じ量を乗せる)
	StatusStack GetStatusStack() const {
		return { .burn = burn ? burn->stack : 0.0f, .freeze = freeze ? freeze->stack : 0.0f };
	}
};

// 弾の性質(発動条件ごと)
struct BulletTraits {
	Move move;
	Around around;
	OnHitAnything onHitAnything;
	OnHitWall onHitWall;
	OnHitEnemy onHitEnemy;
};
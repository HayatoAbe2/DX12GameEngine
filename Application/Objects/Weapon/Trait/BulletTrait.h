#pragma once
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

// 電撃(周辺の敵にダメージ)
struct Volt {
	// 範囲(半径)
	float range;

	// 元と比較したダメージ割合
	float damage;
};

// 移動の挙動
struct Move {
	std::optional<Orbit> orbit;
	std::optional<Wave> wave;
	std::optional<Accel> accel;
	std::optional<Boomerang> boomerang;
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
	OnHitAnything onHitAnything;
	OnHitWall onHitWall;
	OnHitEnemy onHitEnemy;
};
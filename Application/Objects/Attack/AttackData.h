#pragma once
#include "Data/DataField.h"
#include "Objects/Weapon/WeaponStatus.h"
#include <string>
#include <variant>
#include <vector>

// ------------------------------------------------------------
// 発射の形(1回の発射で、何をどう出すか)
// 形を足すときは、ここに追加して ShotShape に並べ、AttackRunner::Emit に出し方を書く
// ------------------------------------------------------------

// 円形(全方向に等間隔)
struct RingShape {
	static constexpr const char* kType = "ring";
	static constexpr const char* kLabel = "円形";
	int count = 12;	// 弾の数

	template <class Self, class F>
	static void Fields(Self& self, F&& f) {
		f(DataField{ "count", "弾の数", 1.0f, 128.0f, 0.1f }, self.count);
	}
};

// 扇形(狙った向きを中心に等間隔。1発なら真ん中だけ)
struct FanShape {
	static constexpr const char* kType = "fan";
	static constexpr const char* kLabel = "扇形";
	int count = 3;			// 弾の数
	float angle = 60.0f;	// 端から端までの角度(度)

	template <class Self, class F>
	static void Fields(Self& self, F&& f) {
		f(DataField{ "count", "弾の数", 1.0f, 128.0f, 0.1f }, self.count);
		f(DataField{ "angle", "端から端までの角度(度)", 0.0f, 360.0f, 0.5f }, self.angle);
	}
};

// ばらまき(狙った向きを中心に、範囲の中でランダム)
struct ScatterShape {
	static constexpr const char* kType = "scatter";
	static constexpr const char* kLabel = "ばらまき";
	int count = 5;			// 弾の数
	float angle = 60.0f;	// 端から端までの角度(度)

	template <class Self, class F>
	static void Fields(Self& self, F&& f) {
		f(DataField{ "count", "弾の数", 1.0f, 128.0f, 0.1f }, self.count);
		f(DataField{ "angle", "端から端までの角度(度)", 0.0f, 360.0f, 0.5f }, self.angle);
	}
};

// 範囲攻撃(狙った相手の足元に置く。ダメージ・色・状態異常は弾の設定を使う)
struct AreaShape {
	static constexpr const char* kType = "area";
	static constexpr const char* kLabel = "範囲攻撃";
	float radius = 2.0f;		// 範囲の半径
	float delay = 1.5f;			// 判定が出るまでの時間(秒)
	float duration = 0.0f;		// 判定が出ている時間(秒)
	float hitInterval = 0.5f;	// 同じ相手に当たる間隔(秒)
	float lobHeight = 0.0f;		// 弓なりに飛ぶ弾の高さ(0なら予告の輪だけ)

	template <class Self, class F>
	static void Fields(Self& self, F&& f) {
		f(DataField{ "radius", "範囲(半径)", 0.1f, 50.0f, 0.05f }, self.radius);
		f(DataField{ "delay", "判定が出るまでの時間(秒)", 0.0f, 30.0f, 0.01f }, self.delay);
		f(DataField{ "duration", "判定が出ている時間(秒)", 0.0f, 60.0f, 0.01f }, self.duration);
		f(DataField{ "hitInterval", "同じ相手に当たる間隔(秒)", 0.05f, 10.0f, 0.01f }, self.hitInterval);
		f(DataField{ "lobHeight", "弓なりの弾の高さ(0:なし)", 0.0f, 50.0f, 0.1f }, self.lobHeight);
	}
};

// 召喚(撃つ敵のまわりに、別の敵を出す。弾は使わない)
// 召喚された敵は、お金・武器を落とさず、自分では召喚しない
struct SummonShape {
	static constexpr const char* kType = "summon";
	static constexpr const char* kLabel = "召喚";
	std::string enemyName;		// 召喚する敵の名前(Enemies.json)
	int enemyCount = 2;			// 1回に召喚する数
	int maxAlive = 4;			// 自分が召喚した敵が、同時に何体まで残れるか
	float distance = 2.0f;		// 自分からの距離

	template <class Self, class F>
	static void Fields(Self& self, F&& f) {
		f(DataField{ "enemy", "召喚する敵", 0.0f, 0.0f, 0.0f }, self.enemyName);
		f(DataField{ "enemyCount", "1回に召喚する数", 1.0f, 20.0f, 0.1f }, self.enemyCount);
		f(DataField{ "maxAlive", "同時に残れる数", 1.0f, 50.0f, 0.1f }, self.maxAlive);
		f(DataField{ "distance", "自分からの距離", 0.5f, 20.0f, 0.05f }, self.distance);
	}
};

using ShotShape = std::variant<RingShape, FanShape, ScatterShape, AreaShape, SummonShape>;

// ------------------------------------------------------------
// 狙い方
// ------------------------------------------------------------
enum class ShotAim {
	Target,	// 発射のたびに相手を狙い直す
	Locked,	// 攻撃を始めたときの向き・位置のまま
	Fixed,	// 相手に関係なく決まった向き(0度が右、90度が上)
	Count
};

// 発射1つ分(「いつ・何を・どう撃つか」)。攻撃の中では、それぞれが別々に時間を進める
struct AttackShot {
	std::string bulletName;		// 弾の名前(Bullets.json)
	BulletData bullet{};		// 弾の設定(読み込むときに bulletName から入れる)

	float startTime = 0.0f;		// 攻撃が始まってから、最初に撃つまでの時間(秒)
	int repeatCount = 1;		// 撃つ回数
	float interval = 0.2f;		// 撃つ間隔(秒)

	ShotAim aim = ShotAim::Target;
	float angle = 0.0f;			// 狙った向きからずらす角度(度)
	float angleStep = 0.0f;		// 1回撃つごとに足す角度(度)
	float speedStep = 0.0f;		// 1回撃つごとに足す弾速

	ShotShape shape = FanShape{ .count = 1 };

	// 弾の設定を使うか(召喚は使わない)
	bool UsesBullet() const { return !std::holds_alternative<SummonShape>(shape); }
};

// 攻撃1つ分(発射を時間差で重ねたもの)
struct AttackData {
	std::string key;				// 識別名(jsonのキー)
	std::string name;				// 表示名(ログにも出す)
	float waitTime = 1.5f;			// 撃ち終わってから、次の攻撃を始めるまでの時間(秒。予備動作を含む)
	float moveSpeedRate = 0.5f;		// 攻撃中・予備動作中の移動速度(通常の何倍か)
	std::vector<AttackShot> shots;
};

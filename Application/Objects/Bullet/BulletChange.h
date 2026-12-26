#pragma once
#include "Data/DataField.h"
#include <variant>
#include <vector>

// ------------------------------------------------------------
// 弾の途中変化(飛んでいる間に、決まった時間で起こること)
// 種類を足すときは、ここに追加して BulletChangeAction に並べ、BulletChangeRunner::Begin に動きを書く
// ------------------------------------------------------------

// 速さを変える(0にすると止まる)
struct SpeedChange {
	static constexpr const char* kType = "speed";
	static constexpr const char* kLabel = "速さを変える";
	float speed = 0.0f;		// 変えた後の速さ
	float duration = 0.0f;	// 変わり終わるまでの時間(秒。0ならすぐ)

	template <class Self, class F>
	static void Fields(Self& self, F&& f) {
		f(DataField{ "speed", "速さ(0:止まる)", 0.0f, 500.0f, 0.1f }, self.speed);
		f(DataField{ "duration", "かける時間(秒)", 0.0f, 30.0f, 0.01f }, self.duration);
	}
};

// 曲がる(進んでいる向きから)
struct TurnChange {
	static constexpr const char* kType = "turn";
	static constexpr const char* kLabel = "曲がる";
	float angle = 90.0f;	// 曲がる角度(度)
	float duration = 0.0f;	// 曲がり終わるまでの時間(秒。0ならすぐ)

	template <class Self, class F>
	static void Fields(Self& self, F&& f) {
		f(DataField{ "angle", "角度(+:左 -:右)", -3600.0f, 3600.0f, 0.5f }, self.angle);
		f(DataField{ "duration", "かける時間(秒)", 0.0f, 30.0f, 0.01f }, self.duration);
	}
};

// そのときの相手の方へ向き直る(速さはそのまま)
struct AimChange {
	static constexpr const char* kType = "aim";
	static constexpr const char* kLabel = "相手を狙い直す";
	float angle = 0.0f;		// 狙った向きからずらす角度(度)

	template <class Self, class F>
	static void Fields(Self& self, F&& f) {
		f(DataField{ "angle", "ずらす角度(度)", -360.0f, 360.0f, 0.5f }, self.angle);
	}
};

// 分裂する(元の弾は消える。分かれた弾は、残りの寿命と、この後の途中変化を引き継ぐ)
struct SplitChange {
	static constexpr const char* kType = "split";
	static constexpr const char* kLabel = "分裂する";
	static constexpr float kFullAngle = 360.0f;
	int count = 6;				// 分かれる数
	float angle = kFullAngle;	// 端から端までの角度(度。360なら全方向)
	float speed = 8.0f;			// 分かれた弾の速さ
	float radiusRate = 0.7f;	// 分かれた弾の大きさ(元の何倍か)
	float damageRate = 1.0f;	// 分かれた弾のダメージ(元の何倍か)

	template <class Self, class F>
	static void Fields(Self& self, F&& f) {
		f(DataField{ "count", "分かれる数", 1.0f, 64.0f, 0.1f }, self.count);
		f(DataField{ "angle", "広がり(度)", 0.0f, kFullAngle, 0.5f }, self.angle);
		f(DataField{ "speed", "速さ", 0.1f, 500.0f, 0.1f }, self.speed);
		f(DataField{ "radiusRate", "大きさ(倍率)", 0.1f, 10.0f, 0.01f }, self.radiusRate);
		f(DataField{ "damageRate", "ダメージ(倍率)", 0.0f, 10.0f, 0.01f }, self.damageRate);
	}

	// index 番目の弾の、進んでいた向きからの角度(度)
	float GetAngle(int index) const {
		if (count <= 1) { return 0.0f; }
		if (angle >= kFullAngle) { return kFullAngle / float(count) * float(index); }
		return -angle * 0.5f + angle / float(count - 1) * float(index);
	}
};

using BulletChangeAction = std::variant<SpeedChange, TurnChange, AimChange, SplitChange>;

// 途中変化1つ分(「いつ・何が起こるか」)
struct BulletChange {
	float time = 0.5f;	// 弾を撃ってからの時間(秒)
	BulletChangeAction action;
};

// すべて分裂し終わったときに、1発が何発になるか
inline double GetSplitTotal(const std::vector<BulletChange>& changes) {
	double total = 1.0;
	for (const BulletChange& change : changes) {
		if (const auto* split = std::get_if<SplitChange>(&change.action)) { total *= split->count; }
	}
	return total;
}

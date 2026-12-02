#pragma once
#include <array>
#include <cstdint>
#include <random>

/// <summary>
/// ランの乱数(シード値で再現できる)
///
/// 用途ごとに乱数の流れ(ストリーム)を分けている。
/// 例えば敵の動きで乱数を使う回数が変わっても、部屋の抽選やドロップの結果は変わらない。
/// さらに部屋に入るたびに「シード・深さ・入った方向」から各ストリームを作り直すので、
/// 同じシードで同じ道を選べば、それまでの戦い方に関係なく同じ部屋・同じ敵配置になる。
///
/// 見た目だけの乱数(パーティクル・画面揺れなど)は今まで通り GameContext の乱数を使う。
/// </summary>
enum class RandomStream {
	Map,	// 部屋の種類・部屋の形・難易度・報酬の抽選
	Spawn,	// 敵の種類・数・出現位置
	Loot,	// ドロップ・パッシブ・ショップの値段
	AI,		// 敵の行動(フレームの時間で使う回数が変わるので、完全な再現はしない)
	Count
};

class RunRandom {
public:
	static RunRandom& Get() {
		static RunRandom instance;
		return instance;
	}

	// ランの開始(次のランのシードが指定されていればそれを使う)
	void StartRun() {
		if (hasNextSeed_) {
			seed_ = nextSeed_;
			hasNextSeed_ = false;
		} else {
			std::random_device device;
			seed_ = device();
		}
		EnterRoom(0, 0);
	}

	// 部屋に入る(部屋の読み込み・抽選より前に呼ぶ)
	// variant: 同じ深さの部屋を区別する値(入った方向など)
	void EnterRoom(int depth, int variant) {
		for (int i = 0; i < int(RandomStream::Count); ++i) {
			uint64_t key = uint64_t(seed_);
			key = Mix(key ^ (uint64_t(uint32_t(depth)) << 32));
			key = Mix(key ^ (uint64_t(uint32_t(variant)) << 8) ^ uint64_t(i));
			engines_[i].seed(key);
		}
	}

	// 次のランのシードを指定する(デバッグ・シード指定プレイ用)
	void SetNextSeed(uint32_t seed) { nextSeed_ = seed; hasNextSeed_ = true; }
	void ClearNextSeed() { hasNextSeed_ = false; }
	bool HasNextSeed() const { return hasNextSeed_; }

	// 今のランのシード
	uint32_t GetSeed() const { return seed_; }

	// min 以上 max 以下の整数
	int Int(RandomStream stream, int min, int max) {
		if (max <= min) { return min; }
		uint64_t range = uint64_t(int64_t(max) - int64_t(min)) + 1;
		return int(int64_t(min) + int64_t(Engine(stream)() % range));
	}

	// min 以上 max 未満の小数
	float Float(RandomStream stream, float min, float max) {
		// 上位24bitを使って [0,1) にする(処理系によらず同じ値になる)
		float t = float(Engine(stream)() >> 40) / float(1 << 24);
		return min + (max - min) * t;
	}

private:
	RunRandom() { StartRun(); }

	std::mt19937_64& Engine(RandomStream stream) { return engines_[size_t(stream)]; }

	// SplitMix64 の混ぜ方(近い値からでも大きく違う値を作る)
	static uint64_t Mix(uint64_t x) {
		x += 0x9E3779B97F4A7C15ull;
		x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ull;
		x = (x ^ (x >> 27)) * 0x94D049BB133111EBull;
		return x ^ (x >> 31);
	}

	uint32_t seed_ = 0;
	uint32_t nextSeed_ = 0;
	bool hasNextSeed_ = false;
	std::array<std::mt19937_64, size_t(RandomStream::Count)> engines_;
};

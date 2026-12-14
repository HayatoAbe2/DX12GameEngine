#pragma once
#include "GameCommon.h"

/// <summary>
/// 落ちているアイテムの光の柱(どこに落ちているかを遠くから分かるようにする)
/// 足元から上へ伸びる光の柱がゆっくり明滅し、光の粒が昇る。プレイヤーが近づくと薄くなる
/// </summary>
class ItemBeacon final {
public:
	// pos: アイテムの位置(足元) color: 柱の色 isForSale: 売り物(店に並ぶので控えめにする)
	ItemBeacon(const Vector3& pos, const Vector4& color, bool isForSale);
	// playerPos: プレイヤーの位置(近いと薄くする)
	void Update(const Vector2& playerPos);
	void Draw();

	// アイテムが動いたとき(吸い寄せなど)に位置を合わせる
	void SetPosition(const Vector3& pos) { pos_ = pos; }

private:
	void SetPillarColor(Primitive* pillar, const Vector4& color, float alpha);

	std::unique_ptr<Primitive> glow_;	// 外側のやわらかい光(なめらかに上へ消える)
	std::unique_ptr<Primitive> streak_;	// 外側の筋模様(回してゆらめかせる)
	std::unique_ptr<Primitive> core_;	// 中心の明るい芯(白に寄せた色)
	std::unique_ptr<ParticleSystem> particle_;

	Vector3 pos_{};
	Vector4 color_{};
	float alphaRate_ = 1.0f;	// 売り物は控えめにする
	float nearRate_ = 1.0f;		// 近づいたときの薄さ(1: 普段 → kNearAlphaRate)
	float time_ = 0.0f;
	float emitTimer_ = 0.0f;

	// ---- 形 ----
	static constexpr float kMeshHeight = 3.0f;		// 円柱のメッシュの高さ(エンジン側の決まり)
	static constexpr float kHeight = 4.0f;			// 柱の高さ
	static constexpr float kOuterRadius = 0.45f;	// 外側の光の太さ
	static constexpr float kStreakRadius = 0.5f;	// 筋模様の太さ
	static constexpr float kCoreRadius = 0.15f;		// 芯の太さ
	static constexpr float kSpinSpeed = 0.6f;		// 柱の模様が回る速さ(ラジアン/秒)

	// ---- 明るさ ----
	static constexpr float kOuterAlpha = 0.5f;
	static constexpr float kStreakAlpha = 0.8f;
	static constexpr float kCoreAlpha = 0.9f;
	static constexpr float kCoreWhiteRate = 0.5f;	// 芯の色を白に寄せる割合
	static constexpr float kForSaleAlphaRate = 0.45f;	// 売り物の明るさの倍率
	static constexpr float kPulseSpeed = 2.4f;			// 明滅の速さ(ラジアン/秒)
	static constexpr float kPulseDepth = 0.35f;			// 明滅の深さ(0〜1。暗いときにこの割合だけ暗くなる)

	// ---- 出てくるとき ----
	static constexpr float kGrowTime = 0.4f;	// 下から伸びきるまで(秒)

	// ---- 近づいたとき ----
	static constexpr float kNearDistance = 2.5f;	// この距離より近いと薄くする
	static constexpr float kNearAlphaRate = 0.25f;	// 近いときの明るさの倍率
	static constexpr float kNearFadeSpeed = 6.0f;	// 薄くなる・戻る速さ(1/秒)

	// ---- 光の粒 ----
	static constexpr int kParticleNum = 32;
	static constexpr float kEmitInterval = 0.12f;	// 粒を出す間隔(秒)
	static constexpr float kParticleRiseMin = 1.2f;	// 昇る速さ(1秒あたり)
	static constexpr float kParticleRiseMax = 2.2f;
	static constexpr float kParticleSizeMin = 0.08f;
	static constexpr float kParticleSizeMax = 0.16f;
	static constexpr int kParticleLifeMin = 50;		// 寿命(フレーム)
	static constexpr int kParticleLifeMax = 80;
};

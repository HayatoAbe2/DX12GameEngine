#pragma once
#include "GameCommon.h"
#include <array>

class Camera;

/// <summary>
/// 射撃の間隔(次の弾を撃てるまで)の表示
/// 足元の輪・照準の輪・銃口の光・撃てるようになった知らせ(光の輪と音)
/// どれを出すかは ShotCooldownTuning で切り替える
/// </summary>
class ShotCooldownDisplay {
public:
	ShotCooldownDisplay();

	// 表示に使うプレイヤーの状態
	struct State {
		Vector3 footPosition{};			// 足元の位置
		Vector3 muzzlePosition{};		// 銃口の位置
		Vector2 aimDirection{};			// 狙う向き(ワールドのxz)
		Vector2 mouseNdc{};				// マウスの位置(正規化デバイス座標)
		bool useGamepad = false;		// コントローラーで狙っているか
		bool hasWeapon = false;			// 武器を持っているか
		bool isCooling = false;			// 次の弾を待っているか
		float progress = 1.0f;			// 待ちの進み具合(0:撃った直後 → 1:撃てる)
		float coolTime = 0.0f;			// 今の待ち時間の長さ(秒)
		unsigned int dryFireCount = 0;	// 撃てないのに撃とうとした回数(増えたら赤く点滅する)
	};

	void Update(const State& state, const Camera* camera);
	void Draw();

private:
	// 輪(Ring)の満ちている範囲を変える(上から時計回りに progress の分だけ見える)
	static void SetArc(Primitive* primitive, float progress);
	static void SetColor(Primitive* primitive, const Vector4& color);

	// ---- 足元の輪 ----
	std::unique_ptr<Primitive> footTrack_;	// 満ちていない部分(薄い輪)
	std::unique_ptr<Primitive> footFill_;	// 満ちている部分
	// ---- 撃てるようになった知らせ ----
	std::unique_ptr<Primitive> readyFlash_;	// 広がって消える光の輪
	// ---- 銃口の光 ----
	std::unique_ptr<Primitive> muzzleGlow_;
	// ---- 照準 ----
	static constexpr int kReticleDotCount = 16;
	std::array<std::unique_ptr<Sprite>, kReticleDotCount> reticleDots_;
	std::unique_ptr<Sprite> reticleCenter_;

	bool hasWeapon_ = false;
	bool showProgress_ = false;		// 満ちていく表示を出しているか(待ち時間が短い武器では出さない)
	float progress_ = 1.0f;
	float flashTime_ = 0.0f;		// 知らせが始まってからの時間(秒)
	bool isFlashing_ = false;
	float dryFireTime_ = 0.0f;		// 撃てない知らせの残り時間(秒)
	unsigned int prevDryFireCount_ = 0;
	float time_ = 0.0f;

	static constexpr const char* kRingTexture = "Resources/Images/UI/CooldownRing.png";
	static constexpr const char* kDotTexture = "Resources/Particle/circle.png";
	static constexpr float kReadySoundSpeed = 1.6f;

	static constexpr float kHeight = 0.06f;				// 足元の輪の高さ
	static constexpr float kMuzzleGlowLift = 0.1f;		// 銃口の光を少し上に出す
	static constexpr float kMuzzleGlowMinRate = 0.25f;	// 撃った直後の光の大きさ(最大の何倍か)
	static constexpr float kMuzzleGlowFlashScale = 0.8f;	// 知らせのとき、どれだけ大きく光るか(足す倍率)
	static constexpr float kMuzzleGlowPulseSpeed = 6.0f;	// 撃てるときのゆらぎの速さ(rad/秒)
	static constexpr float kMuzzleGlowPulse = 0.08f;		// ゆらぎの大きさ(倍率)
	static constexpr Vector2 kReticleDotSize = { 5.0f, 5.0f };
	static constexpr Vector2 kReticleCenterSize = { 4.0f, 4.0f };
	static constexpr float kReticleFlashScale = 0.35f;	// 知らせのとき、照準の輪がどれだけ広がるか(倍率)
	static constexpr float kReticleUnlitAlpha = 0.2f;	// 満ちていない点の濃さ
	static constexpr float kDryFireTime = 0.3f;			// 撃てない知らせの長さ(秒)
	static constexpr float kDryFireBlinkInterval = 0.1f;	// 点滅の間隔(秒)

	static constexpr Vector4 kChargingColor = { 1.0f, 1.0f, 1.0f, 0.85f };	// 待っている間
	static constexpr Vector4 kReadyColor = { 0.45f, 0.85f, 1.0f, 1.0f };	// 撃てる
	static constexpr Vector4 kDryFireColor = { 1.0f, 0.3f, 0.3f, 1.0f };	// 撃てない
};

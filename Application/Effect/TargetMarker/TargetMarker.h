#pragma once
#include "GameCommon.h"

/// <summary>
/// 自動ターゲット中の敵の足元に出す印
/// 回る輪 + 広がって消える波紋。ターゲットが変わると外から縮んで吸い付く
/// </summary>
class TargetMarker {
public:
	TargetMarker();

	/// <param name="hasTarget">ターゲットがいるか</param>
	/// <param name="pos">ターゲットの位置</param>
	/// <param name="radius">ターゲットの半径</param>
	/// <param name="changed">ターゲットが変わったか</param>
	void Update(bool hasTarget, const Vector3& pos, float radius, bool changed);
	void Draw();

private:
	void SetAlpha(Primitive* primitive, float alpha);

	std::unique_ptr<Primitive> ring_;	// 回る輪
	std::unique_ptr<Primitive> pulse_;	// 波紋

	Vector3 pos_{};
	float radius_ = 1.0f;
	float alpha_ = 0.0f;		// 全体の濃さ(出入りのフェード)
	float lockTime_ = 1.0f;		// ターゲットが変わってからの時間(秒)
	float time_ = 0.0f;

	static constexpr float kHeight = 0.07f;
	static constexpr float kRingScale = 1.45f;		// 敵の半径に対する輪の大きさ
	static constexpr float kLockStartScale = 2.4f;	// 吸い付き始めの大きさ(倍率)
	static constexpr float kLockTime = 0.18f;		// 吸い付きにかかる時間
	static constexpr float kRotateSpeed = 3.0f;		// 輪の回転(rad/秒)
	static constexpr float kPulseInterval = 0.8f;	// 波紋の間隔
	static constexpr float kPulseSpread = 0.7f;		// 波紋が広がる量(倍率)
	static constexpr float kFadeSpeed = 8.0f;		// 出入りのフェード(1/秒)
	static constexpr Vector4 kColor = { 1.0f, 0.75f, 0.2f, 1.0f };
};

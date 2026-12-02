#pragma once
#include "GameCommon.h"
#include "Effect/Hit/HitEffect.h"
#include "Effect/Explode/ExplodeEffect.h"
#include "Effect/Death/DeathEffect.h"

class Camera;

/// <summary>
/// 敵や弾が消えたあとで続くエフェクト/パーティクルの管理
/// </summary>
class EffectManager {
public:
	void Initialize();
	void Update();
	void Draw(Camera*camera);

	void SpawnHitEffect(const Vector3& pos);
	void SpawnExplodeEffect(const Vector3 pos);
	void SpawnChargeEffect(const Vector3 pos, const float radius);
	// 敵の撃破(pos: 足元 radius: 敵の半径)
	void SpawnDeathEffect(const Vector3& pos, float radius);
private:
	std::vector<std::unique_ptr<DeathEffect>> death_;
	const Vector4 kDeathColor = { 0.75f, 0.35f, 1.0f, 1.0f };	// 撃破エフェクトの色(紫)
	std::vector<std::unique_ptr<Model>> hitEffect_;
	std::vector<std::unique_ptr<HitEffect>> hitSpark_;
	std::vector<std::unique_ptr<ExplodeEffect>> explode_;
	float hitEffectUpScaleSpeed_ = 0.2f;

	
};


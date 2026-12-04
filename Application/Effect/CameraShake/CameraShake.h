#pragma once
#include "Engine/Scene/Camera/Camera.h"

/// <summary>
/// 画面の揺れの強さ(場面ごと)
/// 揺らすときは CameraShake::Start(camera, CameraShake::kPlayerHit) のように使う
/// </summary>
namespace CameraShake {

	struct Param {
		float amplitude;	// 揺れ幅
		int frame;			// 揺れるフレーム数(だんだん弱まる)
	};

	// ---- 揺れの強さ ----
	inline constexpr Param kPlayerHit = { 1.0f, 3 };		// プレイヤーが弾・ダメージエリアで被弾した
	inline constexpr Param kPlayerContactHit = { 0.5f, 2 };	// プレイヤーが敵に体当たりされた
	inline constexpr Param kEnemyHit = { 0.5f, 2 };			// 敵に弾・ダメージエリアが当たった
	inline constexpr Param kShoot = { 0.2f, 2 };			// プレイヤーが撃った

	inline void Start(Camera* camera, const Param& param) {
		if (camera) { camera->StartShake(param.amplitude, param.frame); }
	}
}

#pragma once
#include "Engine/SceneObject/Lights/DirectionalLight.h"
#include "Engine/SceneObject/Lights/PointLight.h"
#include "Engine/SceneObject/Lights/SpotLight.h"
#include <cstdint>

// ポイントライト最大数(PSと合わせる)
const int maxPointLights = 32;
const int maxSpotLights = 16;

// ダンジョンの雰囲気(霧・キャラクター用ライト)
// Resources/Shaders/Environment.hlsli の Environment と並びを合わせる(16バイト単位)
struct EnvironmentSettings {
	Vector4 fogNearColor = { 0.06f, 0.10f, 0.28f, 1.0f };	// 薄い霧の色(青)
	Vector4 fogFarColor = { 0.16f, 0.05f, 0.26f, 1.0f };	// 濃い霧の色(紫)

	Vector3 fogCenter = {};			// 霧の基準点(プレイヤー)
	float fogStart = 5.0f;			// 霧がかかり始める距離

	float fogEnd = 16.0f;			// 霧が最も濃くなる距離
	float fogMaxDensity = 0.85f;	// 霧の最大濃度(0～1)
	float heightFogTop = -0.3f;		// この高さより下は霧に沈む
	float heightFogBottom = -4.0f;	// この高さで霧が最大

	Vector4 characterAmbient = { 0.22f, 0.22f, 0.30f, 0.0f };	// キャラクターの環境光(rgb)
	Vector4 rimColor = { 0.55f, 0.60f, 1.0f, 0.8f };			// キャラクターの輪郭光(rgb, w:強さ)

	float rimPower = 2.0f;				// 輪郭光の鋭さ
	float characterLightScale = 2.5f;	// キャラクターに当たるライトの倍率
	float characterFogScale = 0.25f;	// キャラクターへの距離霧のかかり具合
	float noiseStrength = 0.35f;		// 霧のムラの強さ

	float time = 0.0f;			// 経過時間(秒)
	float noiseScale = 0.15f;	// 霧のムラの細かさ
	float noiseSpeed = 0.25f;	// 霧の流れる速さ
	int32_t enabled = 0;		// 0なら霧などを使わない(通常のSkybox・ライティング)
};
static_assert(sizeof(EnvironmentSettings) % 16 == 0, "EnvironmentSettings must be 16-byte aligned");

struct LightsForGPU {
	DirectionalLight directionalLight;
	PointLight pointLights[32];
	SpotLight spotLights[16];
	EnvironmentSettings environment;
};
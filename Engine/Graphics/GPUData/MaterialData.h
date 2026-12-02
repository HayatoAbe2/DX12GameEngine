#pragma once
#include "Engine/Math/MathUtils.h"
#include <cstdint>
#include <Windows.h>

// ライティングの種類(シェーダーの kLightingGroup～ と合わせる)
enum class LightingGroup : int32_t {
	Environment = 0,	// 床や壁など(環境の暗さ・霧をそのまま受ける)
	Character = 1,		// キャラクターやアイテム(暗い中でも見えるよう明るく照らす)
};

struct MaterialData {
	Vector4 color;
	int32_t enableLighting;
	int32_t lightingGroup = int32_t(LightingGroup::Environment);
	float padding[2];
	Matrix4x4 uvTransform;
	UINT useTexture;
	float shininess = 32;
	UINT useEnvironmentMap;
	float environmentIntensity;
};
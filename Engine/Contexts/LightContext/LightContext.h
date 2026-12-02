#pragma once
#include "Engine/SceneObject/LightManager/LightManager.h"

/// <summary>
/// ライトの取得や削除の窓口
/// </summary>
class LightContext {
public:
	LightContext(LightManager* lightManager);

	void SetDirectionalLight(DirectionalLight directionalLight);
	int AddPointLight();
	void RemovePointLight(int index);
	PointLight& GetPointLight(int index);
	int AddSpotLight();
	void RemoveSpotLight(int index);
	SpotLight& GetSpotLight(int index);
	void DrawLightImGui();

	// 霧などの環境設定(値を書き換えて使う)
	EnvironmentSettings& GetEnvironment();

private:
	LightManager* lightManager_ = nullptr;
};


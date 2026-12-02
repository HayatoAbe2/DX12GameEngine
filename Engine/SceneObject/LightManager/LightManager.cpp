#include "LightManager.h"
#include "Engine/Graphics/GPUResource/BufferManager/BufferManager.h"
#include "Engine/Graphics/Debug/ImGuiManager/ImGuiManager.h"
#include "Engine/Math/MathUtils.h"

LightManager::~LightManager() {
	lightResource_.Reset();
}

void LightManager::Initialize(BufferManager* bufferManager, Logger* logger) {
	UINT cbSize = (sizeof(LightsForGPU) + 255) & ~255; // 256 の倍数に丸める
	lightResource_ = bufferManager->CreateUploadBuffer(cbSize);
	lightResource_->Map(0, nullptr, reinterpret_cast<void**>(&lightData_));

	for (int i = 0; i < maxPointLights; i++) {
		isPointFree[i] = true;
	}
	for (int i = 0; i < maxSpotLights; i++) {
		isSpotFree[i] = true;
	}
	directionalLightData_.color = { 1.0f, 1.0f, 1.0f, 1.0f };
}

void LightManager::Update() {
	// Directionallight
	lightData_->directionalLight = directionalLightData_;

	// PointLight
	for (int i = 0; i < maxPointLights; i++) {
		if (isPointFree[i]) {
			lightData_->pointLights[i].intensity = 0;
		} else {
			lightData_->pointLights[i] = pointLightsData_[i];
		}
	}

	// SpotLight
	for (int i = 0; i < maxSpotLights; i++) {
		if (isSpotFree[i]) {
			lightData_->spotLights[i].intensity = 0;
		} else {
			lightData_->spotLights[i] = spotLightsData_[i];
		}
	}

	// 霧などの環境設定
	lightData_->environment = environmentData_;
}

void LightManager::DrawImGui() {
#ifdef USE_IMGUI

	if (ImGui::CollapsingHeader("DirectionalLight")) {
		Vector3 dlDir = directionalLightData_.direction;
		ImGui::DragFloat3("Direction", &dlDir.x, 0.01f);
		directionalLightData_.direction = Normalize(dlDir);
		ImGui::ColorEdit4("Color", &directionalLightData_.color.x);
		ImGui::DragFloat("Intensity", &directionalLightData_.intensity, 0.01f);
	}

	if (ImGui::CollapsingHeader("PointLights")) {
		for (int i = 0; i < pointLightsData_.size(); i++) {
			ImGui::PushID(i);  // 同じ UI 名でもIDを変える

			if (ImGui::TreeNode(("PointLight " + std::to_string(i)).c_str())) {
				auto& pl = pointLightsData_[i];

				ImGui::DragFloat3("Position", &pl.position.x, 0.1f);
				ImGui::ColorEdit4("Color", &pl.color.x);
				ImGui::DragFloat("Intensity", &pl.intensity, 0.1f);
				ImGui::DragFloat("Radius", &pl.radius, 0.01f);
				ImGui::DragFloat("Decay", &pl.decay, 0.01f);

				ImGui::TreePop();
			}

			ImGui::PopID();
		}
	}

	if (ImGui::CollapsingHeader("SpotLights")) {
		for (int i = 0; i < spotLightsData_.size(); i++) {
			ImGui::PushID(int(pointLightsData_.size()) + i);

			if (ImGui::TreeNode(("Spot Light " + std::to_string(i)).c_str())) {
				auto& sl = spotLightsData_[i];

				ImGui::DragFloat3("Position", &sl.position.x, 0.1f);
				ImGui::ColorEdit4("Color", &sl.color.x);
				ImGui::DragFloat("Intensity", &sl.intensity, 0.1f);
				Vector3 slDir = spotLightsData_[i].direction;
				ImGui::DragFloat3("Direction", &slDir.x, 0.01f);
				spotLightsData_[i].direction = Normalize(slDir);
				ImGui::DragFloat("Distance", &sl.distance, 0.1f);
				ImGui::DragFloat("Decay", &sl.decay, 0.01f);
				ImGui::DragFloat("CosAngle", &sl.cosAngle, 0.01f);
				ImGui::DragFloat("CosFalloffStart", &sl.cosFalloffStart, 0.01f);

				ImGui::TreePop();
			}

			ImGui::PopID();
		}
	}

	if (ImGui::CollapsingHeader("Environment(霧)")) {
		auto& env = environmentData_;
		bool enabled = env.enabled != 0;
		if (ImGui::Checkbox("有効", &enabled)) { env.enabled = enabled ? 1 : 0; }

		ImGui::SeparatorText("霧");
		ImGui::ColorEdit3("薄い霧の色", &env.fogNearColor.x);
		ImGui::ColorEdit3("濃い霧の色", &env.fogFarColor.x);
		ImGui::DragFloat("かかり始める距離", &env.fogStart, 0.1f, 0.0f, 100.0f);
		ImGui::DragFloat("最も濃くなる距離", &env.fogEnd, 0.1f, 0.0f, 100.0f);
		ImGui::SliderFloat("最大濃度", &env.fogMaxDensity, 0.0f, 1.0f);
		ImGui::DragFloat("高さ霧(上端)", &env.heightFogTop, 0.05f);
		ImGui::DragFloat("高さ霧(下端)", &env.heightFogBottom, 0.05f);
		ImGui::SliderFloat("ムラの強さ", &env.noiseStrength, 0.0f, 1.0f);
		ImGui::DragFloat("ムラの細かさ", &env.noiseScale, 0.005f, 0.0f, 2.0f);
		ImGui::DragFloat("流れる速さ", &env.noiseSpeed, 0.01f, 0.0f, 5.0f);

		ImGui::SeparatorText("キャラクター");
		ImGui::DragFloat("ライト倍率", &env.characterLightScale, 0.05f, 0.0f, 10.0f);
		ImGui::ColorEdit3("環境光", &env.characterAmbient.x);
		ImGui::SliderFloat("距離霧のかかり具合", &env.characterFogScale, 0.0f, 1.0f);
		ImGui::ColorEdit3("輪郭光の色", &env.rimColor.x);
		ImGui::DragFloat("輪郭光の強さ", &env.rimColor.w, 0.01f, 0.0f, 5.0f);
		ImGui::DragFloat("輪郭光の鋭さ", &env.rimPower, 0.05f, 0.1f, 16.0f);
	}
#endif
}


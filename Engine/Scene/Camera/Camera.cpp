#include "Camera.h"
#include "Engine/Scene/DebugCamera/DebugCamera.h"
#include "Engine/Contexts/GameContext/GameContext.h"

Camera::Camera() {
	Update();
}

void Camera::Update(DebugCamera* debugCamera) {
	auto& ctx = GameContext::GetInstance();
	Transform cameraTransform = transform_;

	// シェイク
	if (shakeFrame_ > 0) {
		float t = static_cast<float>(shakeFrame_) / shakeEndFrame_;
		float amp = amplitude_ * t;

		cameraTransform.translate.x += ctx.RandomFloat(-amp, amp);
		cameraTransform.translate.y += ctx.RandomFloat(-amp, amp);
		cameraTransform.translate.z += ctx.RandomFloat(-amp, amp);

		--shakeFrame_;
	}

	// デバッグカメラがONならそちらを使う
	if (debugCamera && debugCamera->IsEnable()) {
		// デバッグカメラのビュー行列を使う
		viewMatrix_ = debugCamera->GetViewMatrix();
	} else {
		// 通常カメラのビュー
		viewMatrix_ = Inverse(MakeAffineMatrix(cameraTransform));
	}

	Vector2 windowSize = ctx.GetWindowSize();
	projectionMatrix_ = MakePerspectiveFovMatrix(kFovY, windowSize.x / windowSize.y);
}

Vector2 Camera::WorldToScreen(const Vector3& worldPosition) const {
	const Vector3 ndc = WorldToNdc(worldPosition);

	// NDC → ピクセル(左上原点、yは下向き)
	const Vector2 windowSize = GameContext::GetInstance().GetWindowSize();
	return { (ndc.x + 1.0f) * 0.5f * windowSize.x, (1.0f - ndc.y) * 0.5f * windowSize.y };
}

Vector3 Camera::WorldToNdc(const Vector3& worldPosition) const {
	return TransformVector(worldPosition, viewMatrix_ * projectionMatrix_);
}

void Camera::StartShake(float amplitude, int frame) {
	amplitude_ = amplitude;
	shakeFrame_ = frame;
	shakeEndFrame_ = frame;
}

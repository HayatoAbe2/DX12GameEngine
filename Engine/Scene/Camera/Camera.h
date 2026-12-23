#pragma once
#include "Engine/Scene/DebugCamera/DebugCamera.h"
class Renderer;

class Camera {
public:
	Camera();

	// 縦の視野角(ラジアン)
	static constexpr float kFovY = 0.45f;

	Transform transform_ = { {1,1,1} };
	Matrix4x4 viewMatrix_;
	Matrix4x4 projectionMatrix_;

	/// <summary>
	/// view,projection行列の更新
	/// </summary>
	/// <param name="debugCamera">デバッグカメラ(なければnullptr)</param>
	void Update(DebugCamera* debugCamera = nullptr);

	void StartShake(float amplitude, int frame);

	/// <summary>
	/// ワールド座標を画面上の位置に変換する(直近のUpdateの行列を使う)
	/// </summary>
	/// <param name="worldPosition">ワールド座標</param>
	/// <returns>画面上の位置(ピクセル、左上原点、yは下向き)</returns>
	Vector2 WorldToScreen(const Vector3& worldPosition) const;

	/// <summary>
	/// ワールド座標を正規化デバイス座標に変換する(直近のUpdateの行列を使う)
	/// </summary>
	/// <param name="worldPosition">ワールド座標</param>
	/// <returns>正規化デバイス座標(x,yは-1～1、yは上向き)</returns>
	Vector3 WorldToNdc(const Vector3& worldPosition) const;
private:
	Vector3 shake_{};
	int shakeFrame_ = 0;
	int shakeEndFrame_;
	float amplitude_ = 0;
};
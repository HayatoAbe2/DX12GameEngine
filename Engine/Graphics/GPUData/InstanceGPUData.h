#pragma once
#include "Engine/Math/MathUtils.h"

struct InstanceGPUData {
	Matrix4x4 WVP;
	Matrix4x4 World;
	Matrix4x4 WorldInverseTranspose;
	Vector4 Color;
};

// インスタンシングモデル用(パーティクルと分けて、インスタンスごとのUVを持つ)
// Instance.VS.hlsl の TransformationMatrix と並びを合わせる
struct InstancedModelGPUData {
	Matrix4x4 WVP;
	Matrix4x4 World;
	Matrix4x4 WorldInverseTranspose;
	Vector4 Color;
	Vector4 UVTransform;	// xy: UVのスケール、zw: UVのオフセット(スクロール)
};
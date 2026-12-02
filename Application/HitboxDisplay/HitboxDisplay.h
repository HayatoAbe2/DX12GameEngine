#pragma once
#include "GameCommon.h"
#include <Objects/Weapon/ShooterInfo/ShooterInfo.h>

/// <summary>
/// 当たり判定の足元表示
/// </summary>
class HitboxDisplay {
public:
	HitboxDisplay(Team team);
	void Update(float radius, Vector2 pos);
	void Draw();
	// 濃さ(0～1)
	void SetAlpha(float alpha);

private:
	// 元の色
	Vector4 baseColor_ = { 1,1,1,1 };

	// 表示する図形(円)
	std::unique_ptr<Primitive> primitive_;

	// 表示する高さ
	const float kHeight = 0.05f;
};


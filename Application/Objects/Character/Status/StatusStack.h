#pragma once

/// <summary>
/// 攻撃に付いた状態異常(1回当たったときに、相手に溜まる量。0なら溜めない)
/// 弾・爆発・範囲攻撃のどれも、これを相手の Character::AddStatusStack に渡す
/// </summary>
struct StatusStack {
	float burn = 0.0f;		// 炎上の蓄積量
	float freeze = 0.0f;	// 凍結のスタック数
};

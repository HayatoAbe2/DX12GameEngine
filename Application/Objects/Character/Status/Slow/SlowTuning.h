#pragma once

/// <summary>
/// 減速の調整値(グループ "Status/Slow")。プレイヤーにも敵にも使う
/// 蓄積はなく、当たるとすぐ遅くなる
/// </summary>
struct SlowTuning {
	float speedRate = 0.4f;	// 移動の速さの倍率
	float duration = 5.0f;	// 時間(秒)

	static SlowTuning& Get();
};

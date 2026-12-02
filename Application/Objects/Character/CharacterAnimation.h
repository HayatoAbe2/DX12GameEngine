#pragma once

/// <summary>
/// キャラが再生するアニメーション1つ分の設定
/// </summary>
struct CharacterAnimation {
	int index = -1;          // モデル内のアニメーション番号(-1で使わない)
	float duration = -1.0f;  // 全体の再生時間(秒)。0以下なら元の長さのまま
	// 攻撃アニメーション用: 弾が出る瞬間に合わせる、アニメーション内の時間(秒。元の長さ基準)
	// 負なら合わせない(弾が出た瞬間に最初から再生)
	float fireTime = -1.0f;
};

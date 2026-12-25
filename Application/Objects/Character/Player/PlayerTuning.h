#pragma once

/// <summary>
/// プレイヤーの調整値(グループ "Player")
/// </summary>
struct PlayerTuning {
	// ---- 基本 ----
	float maxHp = 100.0f;			// 最大HP(フロア開始時)
	float radius = 0.5f;			// 当たり判定の半径
	float weight = 10.0f;			// 重さ(ぶつかったときの押し出しに関係)
	float moveSpeed = 10.0f;		// 移動の速さ(武器の重さで減る前)
	float interactRadius = 1.5f;	// アイテムを拾える範囲

	// ---- 回避 ----
	float dodgeDuration = 0.32f;		// 回避にかかる時間(秒)
	float dodgeDistance = 3.75f;		// 回避で進む距離
	float dodgeInvincibleTime = 0.32f;	// 回避を始めてからの無敵時間(秒)
	float rollAnimTime = 0.38f;			// 転がるアニメーションの長さ(秒)
	float dodgeCooldown = 1.0f;			// 回避を始めてから、次に回避できるまでの時間(秒)

	// ---- 被弾 ----
	float stunTime = 0.25f;				// 被弾時のスタン時間(動けない時間)
	float invincibleAfterStun = 0.75f;	// スタンが終わってからの無敵時間(動けるが、ダメージを受けない)
	float knockbackSpeed = 20.0f;		// 被弾時に飛ばされる速さ
	float hitFlashTime = 0.2f;			// 被弾時に光る時間(秒)

	// ---- 落下 ----
	float fallDamageRate = 0.125f;		// 落下ダメージ(最大HPに対する割合)
	float invincibleAfterFall = 1.0f;	// 落下から戻ったときの無敵時間(秒)

	// ---- 自動ターゲット ----
	bool autoAimEnabled = true;
	float autoAimAngle = 90.0f;		// 狙う向きから何度までの敵に合わせるか(度)
	float autoAimRange = 30.0f;		// 合わせる敵までの最大距離

	// ---- 武器を持つ位置 ----
	float weaponHoldDistance = 1.0f;	// プレイヤーの中心から前方への距離
	float weaponHoldHeight = 0.5f;		// 高さ

	static PlayerTuning& Get();
};

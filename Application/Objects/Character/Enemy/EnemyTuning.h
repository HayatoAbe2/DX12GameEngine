#pragma once

/// <summary>
/// 敵の調整値(グループ "Enemy")
/// 敵ごとの値(HP・速さなど)は敵データ(Resources/Data/Enemies)にある。ここは全種類共通の値
/// </summary>
struct EnemyTuning {
	// ---- 基本 ----
	float weight = 50.0f;		// 重さ(ぶつかったときの押し出しに関係)
	float appearTime = 0.7f;	// 出現にかかる時間(秒)。この間は動かない

	// ---- 被弾 ----
	float hitFlashTime = 0.2f;		// 被弾時に赤くなる時間(秒)
	float stunBaseFrames = 10.0f;	// 被弾時のスタン時間(フレーム)。ここから敵データの stunResist を引く

	// ---- 待機(プレイヤーを見つける前) ----
	float idleMoveSpeedRate = 1.0f / 3.0f;	// うろうろするときの速さ(通常の何倍か)
	float idleMoveTimeMin = 0.5f;			// 歩く時間(秒)
	float idleMoveTimeMax = 2.0f;
	float idleStopTimeMin = 0.5f;			// 止まる時間(秒)
	float idleStopTimeMax = 2.5f;

	// ---- 接近 ----
	float approachTurnIntervalMin = 1.0f / 20.0f;	// 向きを変える(迂回路を組み直す)間隔(秒)
	float approachTurnIntervalMax = 1.0f / 3.0f;

	// ---- 攻撃 ----
	float attackWindupTime = 0.5f;			// 攻撃前の予備動作(膨らむ)を始める、攻撃までの残り時間(秒)
	float attackWindupScale = 1.7f;			// 予備動作で最大どれだけ大きくなるか
	float firstAttackWaitRateMin = 0.3f;	// 出現して最初の攻撃までの待ち時間(攻撃の待ち時間の何倍か。この間でランダム。強敵・ボスは除く)
	float firstAttackWaitRateMax = 0.7f;
	float attackMoveIntervalMin = 0.5f;		// 攻撃中に移動の向きを変える間隔(秒)
	float attackMoveIntervalMax = 0.8f;

	static EnemyTuning& Get();
};

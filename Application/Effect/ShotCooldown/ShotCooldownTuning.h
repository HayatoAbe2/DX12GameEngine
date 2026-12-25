#pragma once

/// <summary>
/// 射撃の間隔(次の弾を撃てるまで)の表示の調整値(グループ "ShotCooldown")
/// 足元の輪・照準の輪・銃口の光・撃てるようになった知らせ。見比べられるよう、それぞれ切り替えられる
/// </summary>
struct ShotCooldownTuning {
	// ---- 表示の切り替え ----
	bool showBar = false;			// 以前の画面中央のバー
	bool showFootRing = true;		// 足元の輪
	bool showReticle = true;		// 照準の輪
	bool showMuzzleGlow = true;		// 銃口の光
	bool showReadyFlash = true;		// 撃てるようになった瞬間の知らせ(光の輪と音)

	// 連射間隔がこれより短い武器は、輪の満ちていく表示と知らせを出さない(秒)
	float minCoolTime = 0.4f;

	// ---- 足元の輪 ----
	float footRingRadius = 1.1f;	// 半径(ワールドの長さ)
	float footRingTrackAlpha = 0.25f;	// 満ちていない部分の濃さ

	// ---- 照準 ----
	float reticleRadius = 20.0f;			// 輪の半径(UI座標)
	float reticleGamepadDistance = 150.0f;	// コントローラーのとき、プレイヤーからどれだけ離して出すか(UI座標)

	// ---- 銃口の光 ----
	float muzzleGlowSize = 0.6f;	// いちばん大きいときの大きさ(ワールドの長さ)

	// ---- 撃てるようになった知らせ ----
	float readyFlashTime = 0.3f;		// 光の輪が広がって消えるまでの時間(秒)
	float readyFlashScale = 1.8f;		// 光の輪がどこまで広がるか(足元の輪の何倍か)
	float readySoundVolume = 0.35f;		// 音の大きさ

	static ShotCooldownTuning& Get();
};

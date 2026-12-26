#pragma once

/// <summary>
/// ボスのカットインの調整値(グループ "BossCutIn")
/// カメラの距離と高さはボスの半径に対する倍率なので、大きさの違うボスでも同じように映る
/// </summary>
struct BossCutInTuning {
	float holdTime = 1.4f;			// 出終わってから、消え始めるまでの時間(秒)
	float cameraYaw = 210.0f;		// カメラの向き(度。180で正面)
	float cameraPitch = -8.0f;		// カメラの見下ろす角度(度。マイナスで見上げる)
	float cameraDistance = 8.6f;	// カメラの距離(ボスの半径の何倍か)
	float lookHeight = 1.0f;		// カメラが見る高さ(ボスの半径の何倍か)

	static BossCutInTuning& Get();
};

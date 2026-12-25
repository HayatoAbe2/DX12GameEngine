#pragma once

/// <summary>
/// 戦闘カメラの調整値(グループ "Camera")
/// プレイヤーと生きている敵が全員、余白を残して映るように引いたり寄ったりする
/// </summary>
struct CameraTuning {
	float characterPadding = 2.0f;	// キャラの半径に足す、周りの余裕(ワールドの長さ)
	float screenMarginX = 0.85f;	// 画面の横幅の何割の内側に収めるか(0~1)
	float screenMarginY = 0.75f;	// 画面の縦幅の何割の内側に収めるか(上のHPなどのUIの分、横より狭く)
	float maxScale = 1.6f;			// いちばん引いたときの距離(通常の何倍か)
	float followSpeed = 6.0f;		// 注視点が目標へ近づく速さ(大きいほど速い)
	float zoomOutSpeed = 3.0f;		// 引く速さ(敵が画面から出ないよう早めに)
	float zoomInSpeed = 1.5f;		// 寄る速さ(ゆっくり戻す)

	static CameraTuning& Get();
};

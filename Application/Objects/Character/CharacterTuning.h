#pragma once

/// <summary>
/// キャラクター共通の調整値(グループ "Character")
/// </summary>
struct CharacterTuning {
	float fallSpeed = 0.7f;	// 穴に落ちる速さ(1フレームあたり)
	float fallTime = 0.5f;	// 落ち始めてから、落下が終わるまでの時間(秒)

	static CharacterTuning& Get();
};

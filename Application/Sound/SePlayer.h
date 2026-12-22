#pragma once
#include "GameCommon.h"
#include "Sound/SoundSettings.h"

/// <summary>
/// 効果音を鳴らす(設定の効果音の音量を掛ける)
/// ゲームの効果音はここから鳴らす(エンジンの SoundPlay を直接呼ぶと音量設定が掛からない)
/// </summary>
namespace SePlayer {
	// speed: 再生速度(2.0で2倍速。音の高さも同じ割合で変わる)
	inline void Play(const wchar_t* filename, float volume = 1.0f, float speed = 1.0f) {
		const float seVolume = SoundSettings::Get().GetVolume(SoundCategory::SE);
		GameContext::GetInstance().Audio().SoundPlay(filename, false, volume * seVolume, speed);
	}
}

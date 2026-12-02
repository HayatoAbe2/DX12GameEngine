#pragma once
#include "Engine/Io/AudioSystem/AudioSystem.h"

/// <summary>
/// 音声関連関数の窓口
/// </summary>
class AudioContext {
public:
	AudioContext(AudioSystem* audio);

	void SoundLoad(const wchar_t* filename);

	// 再生(先に読み込みが必要)
	void SoundPlay(const wchar_t* filename, bool isLoop, float volume = 1.0f);

	// 止める(この音を再生中のものすべて。BGMの停止など)
	void SoundStop(const wchar_t* filename);

	// 削除(任意。呼ばなくても終了時に消える。再生中なら止めてから消す)
	void SoundUnload(const wchar_t* filename);

private:
	AudioSystem* audio_ = nullptr;
};


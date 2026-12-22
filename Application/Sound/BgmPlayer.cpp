#include "BgmPlayer.h"
#include "GameCommon.h"
#include "Sound/SoundSettings.h"
#include <algorithm>

BgmPlayer& BgmPlayer::Get() {
	static BgmPlayer instance;
	return instance;
}

void BgmPlayer::Play(const std::wstring& file, float volume, float fadeTime) {
	if (file == current_) { return; } // 同じBGMなら何もしない
	current_ = file;
	fadeTime_ = fadeTime;

	auto& audio = GameContext::GetInstance().Audio();

	// 今流れているものはフェードアウト
	for (Track& track : tracks_) {
		track.fadingIn = false;
	}
	if (file.empty()) { return; } // 無音

	// フェードアウト中の同じBGMがあれば、そこから大きくし直す
	auto it = std::find_if(tracks_.begin(), tracks_.end(), [&](const Track& t) { return t.file == file; });
	if (it != tracks_.end()) {
		it->volume = volume;
		it->fadingIn = true;
		return;
	}

	// 新しく音量0で流し始め、フェードイン
	audio.SoundLoad(file.c_str());
	audio.SoundPlay(file.c_str(), true, 0.0f);
	tracks_.push_back({ file, volume, 0.0f, true });
}

void BgmPlayer::Update() {
	auto& ctx = GameContext::GetInstance();
	auto& audio = ctx.Audio();

	// 1フレームで変える量(フェード時間が0なら一気に変える)
	const float step = fadeTime_ > 0.0f ? ctx.GetDeltatime() / fadeTime_ : 1.0f;

	// 設定のBGMの音量(毎フレーム掛け直すので、設定を変えるとすぐ反映される)
	const float bgmVolume = SoundSettings::Get().GetVolume(SoundCategory::BGM);

	for (Track& track : tracks_) {
		track.level = std::clamp(track.level + (track.fadingIn ? step : -step), 0.0f, 1.0f);
		audio.SetVolume(track.file.c_str(), track.volume * track.level * bgmVolume);
	}

	// フェードアウトし終わったものは止める
	std::erase_if(tracks_, [&](const Track& track) {
		if (track.fadingIn || track.level > 0.0f) { return false; }
		audio.SoundStop(track.file.c_str());
		return true;
		});
}

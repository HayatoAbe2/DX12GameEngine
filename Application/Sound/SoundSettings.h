#pragma once
#include <array>
#include <filesystem>

// ゲームでの音の用途(用途ごとに音量を変えられる)
enum class SoundCategory {
	SE,		// 効果音
	BGM,	// 音楽
	Count
};

/// <summary>
/// BGM・効果音の音量設定(ファイルに保存して、次に起動したときも同じにする)
/// 音を鳴らすときに、ここの音量を掛ける(効果音は SePlayer、BGM は BgmPlayer が掛ける)
/// 最初に Get したときにファイルから読み込む
/// </summary>
class SoundSettings {
public:
	static SoundSettings& Get();

	// 音量(0~1)
	float GetVolume(SoundCategory category) const { return volumes_[size_t(category)]; }
	// 音量を変える(保存はしない。BGM は BgmPlayer の次の更新で反映される)
	void SetVolume(SoundCategory category, float volume);
	// 段階で変える(+1で1段階大きく)
	void StepVolume(SoundCategory category, int step);

	// ファイルに保存する(変わっていなければ何もしない)
	void Save();

	static constexpr float kDefaultBgmVolume = 0.7f;
	static constexpr float kDefaultSeVolume = 0.8f;
	static constexpr float kMaxVolume = 1.0f;	// 音量の上限(1で元の大きさ)
	static constexpr float kVolumeStep = 0.1f;	// 1段階で変える量

private:
	SoundSettings();
	void Load();

	inline static const std::filesystem::path kFilePath = "Resources/Data/Settings/Sound.json";

	std::array<float, size_t(SoundCategory::Count)> volumes_{ kDefaultSeVolume, kDefaultBgmVolume };
	bool isDirty_ = false;
};

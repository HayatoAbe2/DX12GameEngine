#pragma once
#include <string>
#include <vector>

/// <summary>
/// BGMの切り替え(フェードで入れ替える)
/// シーンをまたいで使うので1つだけ持つ。毎フレーム Update を呼ぶ
/// </summary>
class BgmPlayer {
public:
	static BgmPlayer& Get();

	// BGMのファイル
	static constexpr const wchar_t* kMainBgm = L"Resources/Sounds/BGM/Title.mp3";	// タイトル・ゲーム中
	static constexpr const wchar_t* kBossBgm = L"Resources/Sounds/BGM/Boss.mp3";	// ボスがいる間
	static constexpr const wchar_t* kSilence = L"";									// 無音

	static constexpr float kDefaultVolume = 0.7f;	// BGMの音量
	static constexpr float kDefaultFadeTime = 1.0f;	// 切り替えのフェード時間(秒)

	/// <summary>
	/// 流すBGMを指定する(今流れているものはフェードアウトし、指定したものがフェードインする)
	/// 同じBGMを指定し続けても流し直さない。kSilence なら無音にする
	/// </summary>
	void Play(const std::wstring& file, float volume = kDefaultVolume, float fadeTime = kDefaultFadeTime);

	// フェードを進める(毎フレーム呼ぶ)
	void Update();

	// 今流そうとしているBGM(無音なら空)
	const std::wstring& GetCurrent() const { return current_; }

private:
	BgmPlayer() = default;

	struct Track {
		std::wstring file;
		float volume = 1.0f;	// 最大の音量
		float level = 0.0f;		// フェードの進み具合(0:無音 〜 1:最大)
		bool fadingIn = false;	// true:大きくしている false:小さくして、0になったら止める
	};
	std::vector<Track> tracks_;

	std::wstring current_;
	float fadeTime_ = kDefaultFadeTime;
};

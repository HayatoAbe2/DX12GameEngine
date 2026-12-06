#pragma once
#include <xaudio2.h>
#include <wrl.h>
#include <string>
#include <unordered_map>
#include <vector>
class AudioSystem {
public:
	// 再生速度の上限(XAudio2 の最大周波数比。これより速くは再生できない)
	static constexpr float kMaxSpeed = 4.0f;
private:
	// 音声データ
	struct SoundData {
		// 波形フォーマット
		WAVEFORMATEX wfex;
		// バッファ
		std::vector<BYTE> buffer;
		// バッファのサイズ
		unsigned int bufferSize;
	};

public:

	/// <summary>
	/// 初期化
	/// </summary>
	void Initialize();

	/// <summary>
	/// 終了時に呼び出す
	/// </summary>
	void Finalize();

	/// <summary>
	/// 音声の読み込み
	/// </summary>
	/// <param name="filename">ファイルパス</param>
	void SoundLoad(const wchar_t* filename);

	/// <summary>
	/// メモリ解放
	/// </summary>
	/// <param name="filename">ファイルパス</param>
	void SoundUnload(const wchar_t* filename);

	/// <summary>
	/// 再生
	/// </summary>
	/// <param name="filename">ファイルパス</param>
	/// <param name="speed">再生速度(2.0で2倍速。音の高さも同じ割合で変わる)</param>
	void SoundPlay(const wchar_t* filename,bool isLoop = false,float volume = 1.0f, float speed = 1.0f);

	/// <summary>
	/// 再生中の音の音量を変える(この音を再生中のものすべて。BGMのフェードなど)
	/// </summary>
	void SetVolume(const wchar_t* filename, float volume);

	/// <summary>
	/// 指定した音を止める(BGMなど、ループ再生を止めたいとき)
	/// </summary>
	/// <param name="filename">ファイルパス</param>
	void SoundStop(const wchar_t* filename);

	/// <summary>
	/// 止める
	/// </summary>
	void StopAll();


private:

	// ロードした音声データを格納
	std::unordered_map<std::wstring, SoundData> soundMap_;

	// XAudio2のインスタンス
	Microsoft::WRL::ComPtr<IXAudio2>xAudio2_;

	// マスターボイス
	IXAudio2MasteringVoice* masterVoice_;

	// 再生中の音(どのファイルの音か覚えておき、そのデータを消す前に止める)
	struct PlayingVoice {
		IXAudio2SourceVoice* voice = nullptr;
		std::wstring filename;
	};
	std::vector<PlayingVoice> voices_;

	// 再生し終わった音を片付ける(放っておくと再生のたびに増え続ける)
	void CleanupFinishedVoices();
	// 指定したファイルの音を止めて片付ける(filename が空なら全部)
	void DestroyVoices(const std::wstring& filename);

};


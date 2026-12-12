#pragma once
#include "GameCommon.h"
#include "Tutorial/TutorialManager.h"
#include "UI/Icons/ControlIcons.h"
#include <array>
#include <string>
#include <vector>

/// <summary>
/// チュートリアルの説明(画面の上の中央に固定して出す)
/// 段階ごとの文と操作アイコンは kDataPath から読む
/// 文の中の {icon} の所に操作アイコンを入れる({icon} がなければ文の前に入れる)
/// アイコンは、コントローラーがつながっていればコントローラーの絵を出す
/// </summary>
class TutorialUI {
public:
	TutorialUI();
	// 説明を読み込む(チュートリアルが始まるたびに読み直すので、遊びながら文を直せる)
	void Load();
	// 段階が変わったら出し直す
	void Update(const TutorialManager& tutorial, float deltaTime);
	// 描画
	void Draw();

private:
	static constexpr const char* kDataPath = "Resources/Data/Tutorial/Tutorial.json";
	static constexpr const char* kIconMarker = "{icon}";	// 文の中の、アイコンを入れる所
	static constexpr size_t kMaxIcons = 4;					// 1つの段階で並べられるアイコンの数

	// 段階ごとの説明
	struct StageText {
		std::string text;
		std::vector<ControlIcons::Cell> keyIcons;	// キーボード・マウス
		std::vector<ControlIcons::Cell> padIcons;	// コントローラー
	};

	// アイコンの名前(データに書く名前)から、画像のマスを探す
	static bool FindKeyIcon(const std::string& name, ControlIcons::Cell& cell);
	static bool FindPadIcon(const std::string& name, ControlIcons::Cell& cell);

	std::array<StageText, size_t(TutorialStage::Count)> stages_;

	// アイコン(同じフレームに何個も描くので、1個ずつスプライトを持つ)
	std::array<std::unique_ptr<Sprite>, kMaxIcons> keyIconSprites_;
	std::array<std::unique_ptr<Sprite>, kMaxIcons> padIconSprites_;
	// 背景
	std::unique_ptr<Sprite> background_;

	bool isActive_ = false;
	TutorialStage stage_ = TutorialStage::Move;
	float appear_ = 0.0f;	// 出てくるアニメーション(0:出始め 1:出終わり)
	float doneFlash_ = 0.0f;	// 段階を終えた合図(枠の背景を緑に光らせる。1から0へ)

	// ---- レイアウト(UI座標px) ----
	static constexpr float kPanelTop = 12.0f;			// 枠の上端(画面の上から)
	static constexpr float kPanelPadding = 14.0f;		// 枠の内側の余白
	static constexpr float kHeaderGap = 6.0f;			// 見出しと説明の間
	static constexpr float kHeaderSize = 20.0f;			// 見出し「チュートリアル 1 / 6」の文字の大きさ
	static constexpr float kTextSize = 26.0f;			// 説明の文字の大きさ(1行で出す。折り返さないので、左上のお金の表示にかからないよう16文字くらいまでにする)
	static constexpr float kIconSize = 44.0f;			// アイコンの大きさ
	static constexpr float kIconGap = 2.0f;				// アイコン同士の間
	static constexpr float kIconTextGap = 4.0f;			// アイコンと文の間
	static constexpr Vector4 kBackgroundColor = { 0.0f, 0.0f, 0.0f, 0.55f };
	static constexpr Vector4 kHeaderColor = { 1.0f, 0.85f, 0.35f, 1.0f };	// 見出しの色
	static constexpr Vector4 kClearColor = { 0.55f, 1.0f, 0.55f, 1.0f };	// 終わったときの説明の色

	// ---- アニメーション ----
	static constexpr float kAppearTime = 0.3f;			// 段階が変わって出てくるまで(秒)
	static constexpr float kAppearOffset = 16.0f;		// 出てくるときに、上から下りてくる距離
	static constexpr float kDoneFlashTime = 0.6f;		// 段階を終えた合図が消えるまで(秒)
	static constexpr Vector4 kDoneFlashColor = { 0.35f, 0.8f, 0.35f, 0.75f };	// 段階を終えた合図の背景の色
};

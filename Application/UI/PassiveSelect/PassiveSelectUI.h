#pragma once
#include "Engine/App/WindowConfig.h"
#include "GameCommon.h"
#include <memory>
#include <string>
#include <vector>

class Passive;

/// <summary>
/// パッシブを1つ選ぶ画面(ショップで買った後に出す)
/// 出ている間(IsActive)は、GameScene がゲームの更新を止める
/// </summary>
class PassiveSelectUI {
public:
	PassiveSelectUI();
	~PassiveSelectUI();

	// 選択肢を並べて開く
	void Open(std::vector<std::unique_ptr<Passive>> passives);
	// 選ばずに閉じる(部屋を作り直すとき)
	void Close();
	bool IsActive() const { return phase_ != Phase::None; }

	// 入力を処理する。選び終わって画面が閉じたときだけ、選んだものを返す(それ以外は nullptr)
	std::unique_ptr<Passive> Update(float deltaTime);
	void Draw();

	// 選択肢を、読み直したデータにする(エディタで保存したとき)
	void RefreshPassives();

private:
	enum class Phase {
		None,
		Select,	// 選んでいる
		Out,	// 選んだので消える
	};

	// 選択肢1つ(アイコンは Passive のものを借り、渡すときに元の大きさへ戻す)
	struct Card {
		std::unique_ptr<Passive> passive;
		Vector2 iconSize{};
	};

	void ChangePhase(Phase phase);
	// カードの左上(出てくる動きは含まない)
	Vector2 CardPos(int index) const;
	void DrawCard(int index, float outRate);
	// 説明(1行ごとに中央ぞろえ。長い行は、同じくらいの長さに分ける)
	void DrawDescription(const std::string& text, const Vector2& centerTop, float alpha);
	void DrawGuide(float alpha);
	// 塗りつぶした四角を描く(1フレームに何個でも描けるよう、スプライトを使い回す)
	void DrawRect(const Vector2& leftTop, const Vector2& size, const Vector4& color, float alpha);
	// 文字を中央ぞろえで描く(centerTop: 上端の中央)
	void DrawCenterText(const std::string& text, const Vector2& centerTop, float size, const Vector4& color, float alpha, float maxWidth = 0.0f);

	Phase phase_ = Phase::None;
	float time_ = 0.0f;	// 今の段階に入ってからの時間
	int cursor_ = 0;
	std::vector<Card> cards_;	// 選ばなかったものも、次に開くまで持つ(GPUが使い終わる前に消さないように)

	std::vector<std::unique_ptr<Sprite>> rects_;
	size_t rectIndex_ = 0;

	// ---- 時間(秒) ----
	static constexpr float kFadeTime = 0.2f;		// 暗くなる・文字が出るまで
	static constexpr float kCardInTime = 0.25f;		// カード1枚が出てくるまで
	static constexpr float kCardInDelay = 0.07f;	// 次のカードが出始めるまで
	static constexpr float kInputLockTime = 0.35f;	// 開いてすぐは決定できない(直前の操作で選ばないように)
	static constexpr float kOutTime = 0.25f;

	// ---- レイアウト(UI座標px) ----
	static constexpr const char* kTitle = "パッシブを1つ選ぶ";
	static constexpr float kTitleY = 70.0f;
	static constexpr float kTitleSize = 44.0f;
	static constexpr Vector2 kCardSize = { 384.0f, 390.0f };
	static constexpr float kCardGap = 24.0f;
	static constexpr float kCardY = 170.0f;
	static constexpr float kCardSlide = 60.0f;			// 出てくるときに下から動く距離
	static constexpr float kSelectedLift = 14.0f;		// 選んでいるカードが上がる高さ
	static constexpr float kFrameWidth = 4.0f;			// 選んでいるカードの枠の太さ
	static constexpr float kCardPadding = 20.0f;		// カードの左右の余白
	static constexpr float kIconCenterY = 105.0f;		// カードの上端から
	static constexpr float kIconSize = 128.0f;
	static constexpr float kSelectedIconScale = 1.12f;	// 選んでいるカードのアイコンの大きさ(倍率)
	static constexpr float kNameY = 190.0f;
	static constexpr float kNameSize = 30.0f;
	static constexpr float kLineY = 240.0f;				// 名前と説明の間の線
	static constexpr float kLineWidth = 2.0f;
	static constexpr float kDescriptionY = 258.0f;
	static constexpr float kDescriptionSize = 20.0f;
	static constexpr float kGuideY = 610.0f;
	static constexpr float kGuideSize = 22.0f;
	static constexpr float kTextOutline = 2.0f;
	static constexpr float kPulseSpeed = 5.0f;			// 枠が脈打つ速さ
	static constexpr float kPulseMin = 0.65f;			// 枠が一番薄いときの濃さ

	static constexpr const wchar_t* kDecideSound = L"Resources/Sounds/SE/press.mp3";

	// ---- 色(画面には、数値より明るく出る) ----
	static constexpr Vector4 kOverlayColor = { 0.005f, 0.005f, 0.015f, 0.75f };
	static constexpr Vector4 kCardColor = { 0.012f, 0.012f, 0.03f, 0.95f };
	static constexpr Vector4 kSelectedCardColor = { 0.035f, 0.035f, 0.09f, 0.98f };
	static constexpr Vector4 kFrameColor = { 0.55f, 0.75f, 1.0f, 1.0f };
	static constexpr Vector4 kLineColor = { 1.0f, 1.0f, 1.0f, 0.2f };
	static constexpr Vector4 kTextColor = { 1.0f, 1.0f, 1.0f, 1.0f };
	static constexpr Vector4 kSubTextColor = { 0.72f, 0.72f, 0.8f, 1.0f };
	static constexpr Vector4 kNameColor = { 0.75f, 0.55f, 1.0f, 1.0f };
};

#pragma once
#include "GameCommon.h"
#include <memory>
#include <string>

class RenderTexture;
class Texture;

/// <summary>
/// ボスが出てきたときのカットイン
/// 斜めの帯の上に、ボスの姿(3Dモデルを描いた絵)と名前を出す
/// 動いている間(IsActive)は、GameScene がゲームの更新を止める
/// </summary>
class BossCutIn {
public:
	// 見せる内容
	struct Content {
		std::string name;
		std::string title;				// 肩書き(空なら出さない)
		std::unique_ptr<Model> model;	// ボスの姿(アニメーション設定済み。無ければ名前だけ出す)
		float radius = 1.0f;			// ボスの半径(カメラの距離を決める)
	};

	BossCutIn();
	~BossCutIn();

	void Start(Content content);
	void Stop();
	bool IsActive() const { return phase_ != Phase::None; }

	// 時間を進める。決定・クリックで飛ばす
	void Update(float deltaTime);

	// ボスの姿を絵にする(描画の最初に呼ぶ。同じフレームに、ほかのレンダーテクスチャは描かない)
	void RenderModel();
	void Draw();

private:
	enum class Phase {
		None,
		In,		// 出てくる
		Hold,	// 見せる
		Out,	// 消える
	};
	void ChangePhase(Phase phase);
	// 今の段階の進み具合(0~1)
	float GetPhaseRate() const;

	void DrawBand(float inRate, float outRate);
	void DrawPicture(float inRate, float outRate, float alpha);
	void DrawTexts(float inRate, float outRate, float alpha);
	void DrawSkipGuide(float alpha);
	void DrawRect(Sprite& sprite, const Vector2& center, const Vector2& size, const Vector4& color);

	Phase phase_ = Phase::None;
	float phaseTime_ = 0.0f;	// 今の段階に入ってからの時間
	float totalTime_ = 0.0f;	// 始まってからの時間
	Content content_;			// 終わっても、次に始めるまで持つ(GPUが使い終わる前に消さないように)

	std::unique_ptr<Camera> camera_;
	std::unique_ptr<RenderTexture> renderTexture_;
	std::shared_ptr<Texture> pictureTexture_;	// 中身はレンダーテクスチャ
	bool hasPicture_ = false;

	std::unique_ptr<Sprite> dim_;
	std::unique_ptr<Sprite> band_;
	std::unique_ptr<Sprite> lineTop_;
	std::unique_ptr<Sprite> lineBottom_;
	std::unique_ptr<Sprite> picture_;
	std::unique_ptr<Sprite> pictureShadow_;
	std::unique_ptr<Sprite> flash_;

	// ---- 時間(秒) ----
	static constexpr float kInTime = 0.3f;
	static constexpr float kOutTime = 0.25f;
	static constexpr float kSkipLockTime = 0.4f;	// 始まってすぐは飛ばせない(戦闘中の操作で飛ばさないように)
	static constexpr float kFlashTime = 0.2f;		// 始まりの光が消えるまで
	static constexpr float kMaxDeltaTime = 0.05f;	// 読み込みなどで止まっても、演出を飛ばさない

	// ---- レイアウト(UI座標px) ----
	static constexpr Vector2 kBandCenter = { 640.0f, 370.0f };
	static constexpr Vector2 kBandSize = { 3200.0f, 270.0f };	// 横長の画面でも端が見えない長さ
	static constexpr float kBandAngle = -0.1f;					// 帯の傾き(ラジアン。マイナスで右上がり)
	static constexpr float kBandSlide = 3000.0f;				// 出入りで帯が動く距離
	static constexpr float kLineWidth = 6.0f;					// 帯の縁の線の太さ
	static constexpr float kLineGap = 10.0f;					// 帯と線の間
	static constexpr Vector2 kPictureCenter = { 360.0f, 350.0f };
	static constexpr float kPictureSize = 900.0f;				// 端で姿が切れないよう、画面の左と上下にはみ出す大きさにする
	static constexpr float kPictureSlide = 700.0f;				// 出入りで姿が動く距離
	static constexpr float kPictureDrift = 40.0f;				// 見せている間に、ゆっくり動く距離
	static constexpr Vector2 kPictureShadowOffset = { -18.0f, 14.0f };
	static constexpr Vector2 kNameCenter = { 900.0f, 355.0f };
	static constexpr float kNameSize = 96.0f;
	static constexpr float kNameMaxWidth = 640.0f;				// これより長い名前は、文字を小さくする
	static constexpr float kNameOutline = 6.0f;
	static constexpr float kTitleSize = 36.0f;
	static constexpr float kTitleGap = 2.0f;					// 肩書きと名前の間
	static constexpr float kTextSlide = 700.0f;					// 出入りで文字が動く距離
	static constexpr float kTextDrift = -24.0f;					// 見せている間に、ゆっくり動く距離
	static constexpr Vector2 kSkipGuideRightBottom = { 1256.0f, 704.0f };
	static constexpr float kSkipGuideSize = 22.0f;

	static constexpr uint32_t kTextureSize = 1024;	// 姿を描く絵の大きさ(px)

	// ---- 色(画面には、数値より明るく出る) ----
	static constexpr Vector4 kDimColor = { 0.0f, 0.0f, 0.0f, 0.6f };
	static constexpr Vector4 kBandColor = { 0.3f, 0.005f, 0.01f, 0.95f };
	static constexpr Vector4 kLineColor = { 1.0f, 0.6f, 0.2f, 1.0f };
	static constexpr Vector4 kShadowColor = { 0.0f, 0.0f, 0.0f, 0.5f };
	static constexpr Vector4 kFlashColor = { 1.0f, 1.0f, 1.0f, 0.6f };
	static constexpr Vector4 kTitleColor = { 1.0f, 0.75f, 0.35f, 1.0f };
	static constexpr Vector4 kOutlineColor = { 0.0f, 0.0f, 0.0f, 1.0f };
};

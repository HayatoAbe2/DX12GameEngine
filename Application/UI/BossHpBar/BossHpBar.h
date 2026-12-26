#pragma once
#include "GameCommon.h"
#include <memory>
#include <string>
#include <vector>

class Enemy;
class EnemyManager;

/// <summary>
/// ボスのHPバー(画面の上の中央、パッシブアイテムのアイコンの下)
/// ボスが出ると0から満タンまで伸び、いなくなると消える
/// 攻撃の段階が変わるHPの位置に印を付ける
/// </summary>
class BossHpBar {
public:
	explicit BossHpBar(const EnemyManager* enemyManager);

	void Update(float deltaTime);
	void Draw();

private:
	// ボスが出たとき、表示する内容を受け取る
	void Show(const Enemy& boss);
	// バーの中の横に長い四角を描く(rate: 左端からの長さの割合)
	void DrawGauge(Sprite& sprite, float rate, const Vector4& color);
	void DrawPhaseMarks();
	void DrawName();
	// 全体の濃さを掛けた色
	Vector4 Fade(const Vector4& color) const { return { color.x, color.y, color.z, color.w * alpha_ }; }

	const EnemyManager* enemyManager_ = nullptr;

	// 表示中のボス(同じボスかどうかを比べるだけ。倒されると消えるので、中身は見ない)
	const Enemy* shownBoss_ = nullptr;
	// 表示する内容(ボスが消えた後も、バーが消えるまで使う)
	std::string name_;
	std::string title_;
	std::vector<float> phaseHpRates_;

	float alpha_ = 0.0f;		// 全体の濃さ
	float fillTime_ = 0.0f;		// 出てからの時間(伸びる演出用)
	float hpRate_ = 0.0f;		// 今のHPの割合
	float delayedRate_ = 0.0f;	// 遅れて縮む分の割合
	float delayTime_ = 0.0f;	// 遅れて縮み始めるまでの残り時間

	std::unique_ptr<Sprite> frame_;
	std::unique_ptr<Sprite> back_;
	std::unique_ptr<Sprite> delayed_;
	std::unique_ptr<Sprite> fill_;
	std::unique_ptr<Sprite> shine_;
	std::vector<std::unique_ptr<Sprite>> marks_;	// 同じフレームに何本も描くので、1本ずつ持つ

	// ---- レイアウト(UI座標px) ----
	static constexpr Vector2 kBarSize = { 560.0f, 18.0f };
	static constexpr float kBarTop = 122.0f;
	static constexpr float kFrameWidth = 3.0f;			// 枠の太さ
	static constexpr float kShineHeightRate = 0.35f;	// 上側の明るい部分の高さ(バーの高さに対する割合)
	static constexpr float kMarkWidth = 3.0f;			// 段階の印の幅
	static constexpr float kNameSize = 28.0f;
	static constexpr float kTitleSize = 18.0f;
	static constexpr float kTitleGap = 12.0f;			// 肩書きと名前の間
	static constexpr float kNameGap = 4.0f;				// 名前とバーの間

	// ---- 時間 ----
	static constexpr float kFillTime = 1.0f;			// 0から満タンまで伸びる時間(秒)
	static constexpr float kFadeInTime = 0.3f;			// 出てくる時間(秒)
	static constexpr float kFadeOutTime = 0.6f;			// 消える時間(秒)
	static constexpr float kDamageDelay = 0.5f;			// ダメージを受けてから、減った分が縮み始めるまで(秒)
	static constexpr float kDelayedShrinkSpeed = 0.4f;	// 減った分が縮む速さ(1秒に縮む割合)

	// ---- 色(画面には、数値より明るく出る) ----
	static constexpr Vector4 kFrameColor = { 0.0f, 0.0f, 0.0f, 0.85f };
	static constexpr Vector4 kBackColor = { 0.03f, 0.02f, 0.025f, 1.0f };
	static constexpr Vector4 kDelayedColor = { 1.0f, 0.6f, 0.2f, 1.0f };
	static constexpr Vector4 kFillColor = { 0.55f, 0.01f, 0.02f, 1.0f };
	static constexpr Vector4 kShineColor = { 1.0f, 1.0f, 1.0f, 0.08f };
	static constexpr Vector4 kMarkColor = { 1.0f, 1.0f, 1.0f, 0.9f };
	static constexpr Vector4 kPassedMarkColor = { 0.2f, 0.2f, 0.2f, 0.6f };	// もう過ぎた段階
	static constexpr Vector4 kOutlineColor = { 0.0f, 0.0f, 0.0f, 1.0f };
};

#pragma once
#include "GameCommon.h"
#include "Timer/Timer.h"
#include <UI/DrawNumbers/DrawNumbers.h>

class Wallet;

/// <summary>
/// 所持金表示
/// </summary>
class MoneyUI {
public:
	MoneyUI(Wallet& wallet);

	// 増減
	void StartEase(int end);
	// 不足
	void StartShake();

	void Draw();

private:
	void Shake(Vector2& drawPos);
	void Ease();

	static constexpr Vector2 kPos = { 350, 20 };		// アイコンの中心
	static constexpr float kIconSize = 32.0f;
	static constexpr float kNumSpacing = 27.0f;		// 数字の間隔
	static constexpr float kDigitSize = 32.0f;		// 数字1つの大きさ
	static constexpr int kMaxDigits = 5;			// 表示する桁数
	static constexpr Vector4 kNormalColor = { 1,1,1,1 };
	static constexpr Vector4 kShortageColor = { 1,0,0,1 };	// お金が足りないとき
	Vector4 color_ = kNormalColor;

	// アイコン
	std::unique_ptr<Sprite> icon_;

	// 数字
	std::unique_ptr<DrawNumbers> drawNum_;

	// 追跡するWallet
	Wallet& wallet_;

	struct MoneyEase {
		int start = 0;
		int end = 0;
		int current = 0;
		float t = 0;

		Timer timer;
	};
	MoneyEase moneyEase_;
	static constexpr float kEaseDuration = 0.4f;	// 増減の数字が動く時間(秒)

	// お金が足りないときの揺れ
	Timer shakeTimer_;
	static constexpr float kShakeDuration = 0.3f;
	static constexpr float kShakeAmplitude = 10.0f;
	static constexpr float kShakeFrequency = 20.0f;
};


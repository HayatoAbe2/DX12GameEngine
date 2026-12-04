#include "MoneyUI.h"
#include "Wallet/Wallet.h"

MoneyUI::MoneyUI(Wallet& wallet) : wallet_(wallet) {
	wallet_ = wallet;
	wallet_.Initialize(this);

	auto& ctx = GameContext::GetInstance();
	auto& asset = ctx.Asset();

	// 画像ロード
	icon_ = asset.LoadSprite("Resources/Images/Items/Coin.png");
	icon_->SetSize({ kIconSize, kIconSize });
	icon_->SetPivot({ 0.5f,0.5f });

	// 数字描画
	drawNum_ = std::make_unique<DrawNumbers>(kMaxDigits);

	// 現在所持金
	moneyEase_.current = wallet_.GetCurrentMoney();
}

void MoneyUI::Shake(Vector2& drawPos) {
	// 所持金不足時の揺れタイマー
	if (shakeTimer_.IsActive()) {
		shakeTimer_.Update();

		float offset = sinf(shakeTimer_.GetRemaining() * kShakeFrequency) * kShakeAmplitude;
		drawPos.x += offset;

		color_ = kShortageColor;
	} else {
		color_ = kNormalColor;
	}
}

void MoneyUI::Ease() {
	if (moneyEase_.timer.IsActive()) {
		moneyEase_.timer.Update();

		float t = 1.0f - (moneyEase_.timer.GetRemaining() / kEaseDuration);
		t = 1.0f - (1.0f - t) * (1.0f - t);
		moneyEase_.current = moneyEase_.start + int((moneyEase_.end - moneyEase_.start) * t);
	}
}

void MoneyUI::StartEase(int end) {
	moneyEase_.timer.Start(kEaseDuration);
	moneyEase_.start = moneyEase_.current;
	moneyEase_.end = end;
}

void MoneyUI::StartShake() {
	shakeTimer_.Start(kShakeDuration);
}

void MoneyUI::Draw() {
	auto& ctx = GameContext::GetInstance();
	auto& render = ctx.Render();

	Vector2 drawPos = kPos;
	Shake(drawPos);
	Ease();

	// アイコン
	icon_->SetPosition({ drawPos.x, drawPos.y });
	render.DrawSprite(icon_.get());

	// 数字
	drawNum_->Draw(moneyEase_.current, kNumSpacing, drawPos + Vector2{ kDigitSize, 0 }, { kDigitSize, kDigitSize }, false, color_);
}

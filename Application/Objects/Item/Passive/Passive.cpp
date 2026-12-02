#include "Passive.h"

Passive::Passive(std::unique_ptr<Sprite> sprite, std::string description, PassiveContext ctx) {
	sprite_ = std::move(sprite);
	sprite_->SetPivot({ 0.5f,0.5f });
	sprite_->SetSize(kSpriteSize);

	// 説明
	description_ = std::move(description);
	if (!description_.empty()) {
		// 背景は文字の大きさに合わせる
		TextStyle style;
		style.size = kDescriptionFontSize;
		descriptionSize_ = GameContext::GetInstance().Render().MeasureString(description_, style);

		background_ = GameContext::GetInstance().Asset().LoadSprite("Resources/Debug/white1x1.png");
		background_->SetPivot({ 0.5f,0.5f });
		background_->SetColor({ 0,0,0,0.5f });
		background_->SetSize(descriptionSize_ + kBackgroundPadding * 2.0f);
	}

	passiveCtx_ = ctx;
}

void Passive::Draw() {
	auto render = GameContext::GetInstance().Render();
	render.DrawSprite(sprite_.get());
}

void Passive::DrawDescription() {
	if (description_.empty()) { return; }
	auto& render = GameContext::GetInstance().Render();

	// 背景
	background_->SetPosition(descriptionPos_);
	render.DrawSprite(background_.get());

	// 文字(中心が表示位置になるよう、左上に直す)
	TextStyle style;
	style.size = kDescriptionFontSize;
	render.DrawString(description_, descriptionPos_ - descriptionSize_ * 0.5f, style);
}

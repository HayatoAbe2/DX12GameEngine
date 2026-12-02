#include "Passive.h"
#include <algorithm>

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

void Passive::SetName(const std::string& name) {
	name_ = name;
	TextStyle style;
	style.size = kNameFontSize;
	nameSize_ = name_.empty() ? Vector2{} : GameContext::GetInstance().Render().MeasureString(name_, style);
	if (background_) {
		background_->SetSize(BlockSize() + kBackgroundPadding * 2.0f);
	}
}

Vector2 Passive::BlockSize() const {
	if (name_.empty()) { return descriptionSize_; }
	return {
		(std::max)(nameSize_.x, descriptionSize_.x),
		nameSize_.y + kNameGap + descriptionSize_.y
	};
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

	// 名前+説明のかたまりの上端
	Vector2 block = BlockSize();
	float top = descriptionPos_.y - block.y * 0.5f;

	// 名前(中央ぞろえ)
	if (!name_.empty()) {
		TextStyle nameStyle;
		nameStyle.size = kNameFontSize;
		nameStyle.color = kNameColor;
		render.DrawString(name_, { descriptionPos_.x - nameSize_.x * 0.5f, top }, nameStyle);
		top += nameSize_.y + kNameGap;
	}

	// 説明(中央ぞろえ)
	TextStyle style;
	style.size = kDescriptionFontSize;
	render.DrawString(description_, { descriptionPos_.x - descriptionSize_.x * 0.5f, top }, style);
}

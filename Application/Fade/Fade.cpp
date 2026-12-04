#include "Fade.h"

Fade::Fade() {
	auto& ctx = GameContext::GetInstance();
	auto& asset = ctx.Asset();
	sprite_ = asset.LoadSprite("resources/Debug/white1x1.png");

	// フェードイン開始
	timer_.Start(kMaxFadeinTimer_);
	fadePhase_ = FadePhase::FadeIn;
}

void Fade::Update() {
	timer_.Update();

	if (!timer_.IsActive()) {
		if (fadePhase_ == FadePhase::FadeIn) fadePhase_ = FadePhase::None;
		if (fadePhase_ == FadePhase::FadeOut) fadePhase_ = FadePhase::Faded;
	}
}

void Fade::Draw() {
	if (maxTime_ > 0) {
		auto& ctx = GameContext::GetInstance();
		auto& render = ctx.Render();

		float alpha = 0;
		switch (fadePhase_) {
		case FadePhase::Faded:
			alpha = 1.0f;
			break;
		case FadePhase::FadeIn:
			alpha = timer_.GetRemaining() / maxTime_;
			break;
		case FadePhase::FadeOut:
			alpha = 1.0f - timer_.GetRemaining() / maxTime_;
			break;
		}
		sprite_->SetColor({ 0,0,0,alpha });
		// ウィンドウ全体を覆う(縦横比が違うときの余白も含めて)
		const WindowConfig::UIRect screen = ctx.GetUIVisibleRect();
		sprite_->SetPosition(screen.origin);
		sprite_->SetSize(screen.size + kOverscan);
		render.DrawSprite(sprite_.get());
	}
}

void Fade::StartFadeIn(float seconds) {
	maxTime_ = seconds;
	timer_.Start(seconds);
	fadePhase_ = FadePhase::FadeIn;
}

void Fade::StartFadeOut(float seconds) {
	maxTime_ = seconds;
	timer_.Start(seconds);
	fadePhase_ = FadePhase::FadeOut;
}

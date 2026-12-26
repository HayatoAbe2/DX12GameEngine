#include "BossHpBar.h"
#include "Objects/Character/Enemy/EnemyManager/EnemyManager.h"
#include "UI/UIStyle.h"
#include <algorithm>

namespace {
	constexpr const char* kWhiteTexture = "Resources/Debug/white1x1.png";
	constexpr float kMinVisibleAlpha = 0.001f;	// これより薄ければ描かない
}

BossHpBar::BossHpBar(const EnemyManager* enemyManager) : enemyManager_(enemyManager) {
	auto& asset = GameContext::GetInstance().Asset();
	for (auto* sprite : { &frame_, &back_, &delayed_, &fill_, &shine_ }) {
		*sprite = asset.LoadSprite(kWhiteTexture);
	}
}

void BossHpBar::Show(const Enemy& boss) {
	shownBoss_ = &boss;
	name_ = boss.GetDisplayName();
	title_ = boss.GetTitle();
	phaseHpRates_ = boss.GetPhaseHpRates();

	auto& asset = GameContext::GetInstance().Asset();
	while (marks_.size() < phaseHpRates_.size()) { marks_.push_back(asset.LoadSprite(kWhiteTexture)); }

	alpha_ = 0.0f;
	fillTime_ = 0.0f;
	hpRate_ = 0.0f;
	delayedRate_ = 0.0f;
	delayTime_ = 0.0f;
}

void BossHpBar::Update(float deltaTime) {
	const Enemy* boss = enemyManager_->GetBoss();
	// 出現し終わるまで待つ(登場のカットインの後に出す)
	if (boss && boss != shownBoss_ && boss->IsAppearing()) { boss = nullptr; }

	float nextRate = 0.0f; // いなくなったら0(倒されたか、穴に落ちた)
	if (boss) {
		if (boss != shownBoss_) { Show(*boss); }
		alpha_ = (std::min)(alpha_ + deltaTime / kFadeInTime, 1.0f);
		fillTime_ = (std::min)(fillTime_ + deltaTime, kFillTime);
		nextRate = std::clamp(boss->GetStatus().hp / boss->GetMaxHP(), 0.0f, 1.0f);
	} else {
		shownBoss_ = nullptr;
		alpha_ = (std::max)(alpha_ - deltaTime / kFadeOutTime, 0.0f);
	}

	// 減ったら、少し待ってから縮める(続けて受けている間は待ち直す)
	if (nextRate < hpRate_) { delayTime_ = kDamageDelay; }
	hpRate_ = nextRate;

	if (delayTime_ > 0.0f) {
		delayTime_ -= deltaTime;
	} else {
		delayedRate_ -= kDelayedShrinkSpeed * deltaTime;
	}
	delayedRate_ = (std::max)(delayedRate_, hpRate_);
}

void BossHpBar::Draw() {
	if (alpha_ <= kMinVisibleAlpha) { return; }
	auto& ctx = GameContext::GetInstance();
	const Vector2 barPos = { (ctx.GetUISize().x - kBarSize.x) * 0.5f, kBarTop };

	frame_->SetPosition(barPos - Vector2{ kFrameWidth, kFrameWidth });
	frame_->SetSize(kBarSize + Vector2{ kFrameWidth * 2.0f, kFrameWidth * 2.0f });
	frame_->SetColor(Fade(kFrameColor));
	ctx.Render().DrawSprite(frame_.get());

	for (Sprite* sprite : { back_.get(), delayed_.get(), fill_.get(), shine_.get() }) { sprite->SetPosition(barPos); }

	// 出てきたときは、0から今のHPまで伸ばす(終わりをゆっくりにする)
	const float remain = 1.0f - fillTime_ / kFillTime;
	const float appearRate = 1.0f - remain * remain * remain;
	DrawGauge(*back_, 1.0f, kBackColor);
	DrawGauge(*delayed_, delayedRate_ * appearRate, kDelayedColor);
	DrawGauge(*fill_, hpRate_ * appearRate, kFillColor);
	DrawGauge(*shine_, hpRate_ * appearRate, kShineColor);

	DrawPhaseMarks();
	DrawName();
}

void BossHpBar::DrawGauge(Sprite& sprite, float rate, const Vector4& color) {
	if (rate <= 0.0f) { return; }
	const float height = (&sprite == shine_.get()) ? kBarSize.y * kShineHeightRate : kBarSize.y;
	sprite.SetSize({ kBarSize.x * rate, height });
	sprite.SetColor(Fade(color));
	GameContext::GetInstance().Render().DrawSprite(&sprite);
}

void BossHpBar::DrawPhaseMarks() {
	auto& ctx = GameContext::GetInstance();
	const float left = (ctx.GetUISize().x - kBarSize.x) * 0.5f;
	for (size_t i = 0; i < phaseHpRates_.size(); ++i) {
		Sprite& mark = *marks_[i];
		mark.SetPosition({ left + kBarSize.x * phaseHpRates_[i] - kMarkWidth * 0.5f, kBarTop });
		mark.SetSize({ kMarkWidth, kBarSize.y });
		mark.SetColor(Fade(hpRate_ <= phaseHpRates_[i] ? kPassedMarkColor : kMarkColor));
		ctx.Render().DrawSprite(&mark);
	}
}

void BossHpBar::DrawName() {
	auto& ctx = GameContext::GetInstance();
	auto& render = ctx.Render();

	TextStyle nameStyle;
	nameStyle.size = kNameSize;
	nameStyle.color = Fade(UIStyle::kValueColor);
	nameStyle.outlineWidth = UIStyle::kTextOutlineWidth;
	nameStyle.outlineColor = Fade(kOutlineColor);
	TextStyle titleStyle = nameStyle;
	titleStyle.size = kTitleSize;
	titleStyle.color = Fade(UIStyle::kLabelColor);

	// 「肩書き 名前」を中央に並べる(下をそろえる)
	const Vector2 nameSize = render.MeasureString(name_, nameStyle);
	const Vector2 titleSize = title_.empty() ? Vector2{} : render.MeasureString(title_, titleStyle);
	const float titleWidth = title_.empty() ? 0.0f : titleSize.x + kTitleGap;
	const float left = (ctx.GetUISize().x - titleWidth - nameSize.x) * 0.5f;
	const float bottom = kBarTop - kFrameWidth - kNameGap;
	if (!title_.empty()) { render.DrawString(title_, { left, bottom - titleSize.y }, titleStyle); }
	render.DrawString(name_, { left + titleWidth, bottom - nameSize.y }, nameStyle);
}

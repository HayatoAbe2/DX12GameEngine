#include "PassiveSelectUI.h"
#include "Objects/Item/Passive/Passive.h"
#include "Objects/Item/Passive/PassiveCatalog.h"
#include "Sound/SePlayer.h"
#include "UI/Icons/MenuInput.h"
#include <algorithm>
#include <cmath>
#include <sstream>

namespace {
	// 0→1 を、終わりに向けてゆっくりにする
	float EaseOut(float rate) {
		const float inverse = 1.0f - std::clamp(rate, 0.0f, 1.0f);
		return 1.0f - inverse * inverse * inverse;
	}

	// コントローラーの決定ボタンから指が離れたか
	// (拾う操作は A を離したときに働くので、離し終わるまでゲームを再開しない)
	bool IsPadConfirmFree() {
		auto& gamepad = GameContext::GetInstance().Input().gamepad;
		return !gamepad.IsPress(XINPUT_GAMEPAD_A) && !gamepad.IsRelease(XINPUT_GAMEPAD_A);
	}
}

PassiveSelectUI::PassiveSelectUI() = default;
PassiveSelectUI::~PassiveSelectUI() = default;

void PassiveSelectUI::Open(std::vector<std::unique_ptr<Passive>> passives) {
	if (passives.empty()) { return; }

	cards_.clear();
	for (auto& passive : passives) {
		const Vector2 iconSize = passive->GetSprite()->GetSize();
		cards_.push_back({ std::move(passive), iconSize });
	}
	cursor_ = 0;
	ChangePhase(Phase::Select);
}

void PassiveSelectUI::Close() {
	ChangePhase(Phase::None);
}

void PassiveSelectUI::ChangePhase(Phase phase) {
	phase_ = phase;
	time_ = 0.0f;
}

void PassiveSelectUI::RefreshPassives() {
	for (Card& card : cards_) {
		if (!card.passive) { continue; }
		if (auto data = PassiveCatalog::Find(card.passive->GetData().key)) { card.passive->SetData(std::move(data)); }
	}
}

Vector2 PassiveSelectUI::CardPos(int index) const {
	const float count = float(cards_.size());
	const float totalWidth = kCardSize.x * count + kCardGap * (count - 1.0f);
	return { WindowConfig::kCenter.x - totalWidth * 0.5f + (kCardSize.x + kCardGap) * float(index), kCardY };
}

std::unique_ptr<Passive> PassiveSelectUI::Update(float deltaTime) {
	if (!IsActive()) { return nullptr; }
	time_ += deltaTime;

	if (phase_ == Phase::Out) {
		if (time_ < kOutTime || !IsPadConfirmFree()) { return nullptr; }
		Card& card = cards_[cursor_];
		Sprite* icon = card.passive->GetSprite();
		icon->SetSize(card.iconSize);
		icon->SetColor({ 1.0f, 1.0f, 1.0f, 1.0f });
		ChangePhase(Phase::None);
		return std::move(card.passive);
	}

	// ---- 選択 ----
	const int count = int(cards_.size());
	cursor_ = (cursor_ + MenuInput::Horizontal() + count) % count;
	bool clicked = false;
	for (int i = 0; i < count; ++i) {
		if (!MenuInput::MouseIn(CardPos(i), kCardSize)) { continue; }
		if (MenuInput::MouseMoved()) { cursor_ = i; }
		if (MenuInput::Click() && time_ >= kInputLockTime) {
			cursor_ = i;
			clicked = true;
		}
	}
	if (clicked || (MenuInput::Confirm() && time_ >= kInputLockTime)) {
		SePlayer::Play(kDecideSound);
		ChangePhase(Phase::Out);
	}
	return nullptr;
}

void PassiveSelectUI::Draw() {
	if (!IsActive()) { return; }
	rectIndex_ = 0;

	const float outRate = phase_ == Phase::Out ? EaseOut(time_ / kOutTime) : 0.0f;
	const float alpha = phase_ == Phase::Out ? 1.0f - outRate : EaseOut(time_ / kFadeTime);

	// 画面を暗くする
	const WindowConfig::UIRect screen = GameContext::GetInstance().GetUIVisibleRect();
	DrawRect(screen.origin, screen.size, kOverlayColor, alpha);

	DrawCenterText(kTitle, { WindowConfig::kCenter.x, kTitleY }, kTitleSize, kTextColor, alpha);
	for (int i = 0; i < int(cards_.size()); ++i) { DrawCard(i, outRate); }
	DrawGuide(alpha);
}

void PassiveSelectUI::DrawCard(int index, float outRate) {
	const Card& card = cards_[index];
	const bool selected = index == cursor_;

	// 左から順に、下から出てくる
	const float inRate = phase_ == Phase::Select ? EaseOut((time_ - kCardInDelay * float(index)) / kCardInTime) : 1.0f;
	const float alpha = inRate * (1.0f - outRate);
	Vector2 pos = CardPos(index);
	pos.y += kCardSlide * (1.0f - inRate) - (selected ? kSelectedLift : 0.0f);
	const float centerX = pos.x + kCardSize.x * 0.5f;

	if (selected) {
		const float pulse = 0.5f + 0.5f * std::sin(time_ * kPulseSpeed);
		const Vector2 frame = { kFrameWidth, kFrameWidth };
		DrawRect(pos - frame, kCardSize + frame * 2.0f, kFrameColor, alpha * (kPulseMin + (1.0f - kPulseMin) * pulse));
	}
	DrawRect(pos, kCardSize, selected ? kSelectedCardColor : kCardColor, alpha);

	// アイコン
	const float iconSize = kIconSize * (selected ? kSelectedIconScale : 1.0f);
	Sprite* icon = card.passive->GetSprite();
	icon->SetSize({ iconSize, iconSize });
	icon->SetPosition({ centerX, pos.y + kIconCenterY });
	icon->SetColor({ 1.0f, 1.0f, 1.0f, alpha });
	GameContext::GetInstance().Render().DrawSprite(icon);

	// 名前と説明
	DrawCenterText(card.passive->GetName(), { centerX, pos.y + kNameY }, kNameSize, kNameColor, alpha);
	DrawRect({ pos.x + kCardPadding, pos.y + kLineY }, { kCardSize.x - kCardPadding * 2.0f, kLineWidth }, kLineColor, alpha);
	DrawDescription(card.passive->GetDescription(), { centerX, pos.y + kDescriptionY }, alpha);
}

void PassiveSelectUI::DrawDescription(const std::string& text, const Vector2& centerTop, float alpha) {
	auto& render = GameContext::GetInstance().Render();
	const float maxWidth = kCardSize.x - kCardPadding * 2.0f;
	Vector2 pos = centerTop;

	std::istringstream stream(text);
	std::string line;
	while (std::getline(stream, line)) {
		TextStyle style;
		style.size = kDescriptionSize;
		const float width = render.MeasureString(line, style).x;
		if (width > maxWidth) {
			// 最後の行が1文字だけにならないよう、行数で割った長さで折り返す
			const float rowCount = std::ceil(width / maxWidth);
			style.maxWidth = (std::min)(maxWidth, width / rowCount + kDescriptionSize);
		}
		DrawCenterText(line, pos, kDescriptionSize, kTextColor, alpha, style.maxWidth);
		pos.y += line.empty() ? kDescriptionSize : render.MeasureString(line, style).y;
	}
}

void PassiveSelectUI::DrawGuide(float alpha) {
	const bool isPad = GameContext::GetInstance().Input().gamepad.IsConnected();
	DrawCenterText(isPad ? "← → : 選ぶ    A : 決定" : "← → : 選ぶ    Space / クリック : 決定",
		{ WindowConfig::kCenter.x, kGuideY }, kGuideSize, kSubTextColor, alpha);
}

void PassiveSelectUI::DrawRect(const Vector2& leftTop, const Vector2& size, const Vector4& color, float alpha) {
	if (rectIndex_ >= rects_.size()) {
		auto sprite = GameContext::GetInstance().Asset().LoadSprite("Resources/Debug/white1x1.png");
		sprite->SetPivot({ 0.0f, 0.0f });
		rects_.push_back(std::move(sprite));
	}
	Sprite* sprite = rects_[rectIndex_++].get();
	sprite->SetPosition(leftTop);
	sprite->SetSize(size);
	sprite->SetColor({ color.x, color.y, color.z, color.w * alpha });
	GameContext::GetInstance().Render().DrawSprite(sprite);
}

void PassiveSelectUI::DrawCenterText(const std::string& text, const Vector2& centerTop, float size, const Vector4& color, float alpha, float maxWidth) {
	auto& render = GameContext::GetInstance().Render();
	TextStyle style;
	style.size = size;
	style.color = { color.x, color.y, color.z, color.w * alpha };
	style.outlineWidth = kTextOutline;
	style.outlineColor.w *= alpha;
	style.maxWidth = maxWidth;
	const float width = render.MeasureString(text, style).x;
	render.DrawString(text, { centerTop.x - width * 0.5f, centerTop.y }, style);
}

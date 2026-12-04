#include "Result.h"
#include "Map/FloorManager/FloorManager.h"
#include "Objects/Character/Player/Player.h"
#include "Objects/Weapon/Weapon.h"
#include "Objects/Item/Passive/Passive.h"
#include "RunStats/RunStats.h"
#include "RunRandom/RunRandom.h"
#include "UI/Icons/UIIcons.h"
#include "UI/Icons/MenuInput.h"
#include <algorithm>
#include <cmath>
#include <format>

namespace {
	float EaseOutCubic(float t) { return 1.0f - (1.0f - t) * (1.0f - t) * (1.0f - t); }
	float EaseOutBack(float t) {
		const float c1 = 1.70158f;
		const float c3 = c1 + 1.0f;
		return 1.0f + c3 * std::pow(t - 1.0f, 3.0f) + c1 * std::pow(t - 1.0f, 2.0f);
	}
}

Result::Result(Fade* fade) : fade_(fade) {
}

void Result::Setup(Player* player) {
	auto& asset = GameContext::GetInstance().Asset();
	const RunStats& run = RunStats::Get();
	isCleared_ = run.isCleared;
	deepest_ = run.deepest;
	maxDepth_ = run.maxDepth;

	// ---- 通った部屋 ----
	routeIcons_.clear();
	for (RoomType type : run.route) {
		auto icon = asset.LoadSprite(UIIcons::RoomIconPath(type));
		icon->SetPivot({ 0.5f, 0.5f });
		icon->SetColor(UIIcons::RoomIconColor(type));
		routeIcons_.push_back(std::move(icon));
	}
	int count = (std::max)(1, int(routeIcons_.size()));
	routeSpacing_ = (std::min)(64.0f, kRouteWidth / float(count));

	deathMark_ = asset.LoadSprite("Resources/Images/UI/Icons/skull.png");
	deathMark_->SetPivot({ 0.5f, 0.5f });
	deathMark_->SetColor(kGameOverColor);

	// ---- 記録 ----
	stats_ = {
		{ "倒した敵", float(run.kills) },
		{ "稼いだお金", float(run.moneyEarned) },
		{ "訪れた部屋", float(run.route.size()) },
		{ "プレイ時間", run.playTime, true },
	};

	// ---- 最後の装備 ----
	weaponIcons_.clear();
	passiveIcons_.clear();
	if (player) {
		for (Weapon* weapon : { player->GetWeapon(), player->GetSubWeapon() }) {
			if (!weapon) { continue; }
			std::string path = UIIcons::WeaponIconPath(weapon->GetData().modelName);
			if (path.empty()) { continue; }
			auto icon = asset.LoadSprite(path);
			icon->SetPivot({ 0.5f, 0.5f });
			icon->SetColor(UIIcons::RarityColor(weapon->GetData().rarity));
			weaponIcons_.push_back(std::move(icon));
		}
		for (Passive* passive : player->GetPassives()) {
			passiveIcons_.push_back(passive->GetSprite());
		}
	}

	// ---- 演出の時刻 ----
	statsTime_ = kRouteTime + kRouteIconInterval * float(routeIcons_.size()) + 0.3f;
	equipmentTime_ = statsTime_ + kStatInterval * float(stats_.size()) + kCountUpTime * 0.5f;
	buttonTime_ = equipmentTime_ + 0.4f;
	endTime_ = buttonTime_ + 0.3f;

	time_ = 0.0f;
	cursor_ = kRetry;
	nextScene_.clear();
	isSetup_ = true;
}

void Result::Update(FloorManager* floor, Player* player) {
	auto& ctx = GameContext::GetInstance();
	auto& scene = ctx.Scene();
	(void)floor;

	if (!isSetup_) {
		Setup(player);
	}

	switch (fade_->GetPhase()) {
	case FadePhase::None:
	{
		time_ += ctx.GetDeltatime();

		// 演出中に決定を押したら最後まで飛ばす
		if (time_ < endTime_) {
			if (MenuInput::Confirm() || MenuInput::Click()) {
				time_ = endTime_;
			}
			return;
		}

		// ---- ボタン ----
		if (MenuInput::Horizontal() != 0) {
			cursor_ = 1 - cursor_;
		}
		bool clicked = false;
		for (int i = 0; i < kButtonCount; ++i) {
			Vector2 pos = { kScreenCenterX + (i == kRetry ? -kButtonSize.x - 20.0f : 20.0f), kButtonY };
			if (MenuInput::MouseIn(pos, kButtonSize)) {
				if (MenuInput::MouseMoved()) { cursor_ = i; }
				if (MenuInput::Click()) { cursor_ = i; clicked = true; }
			}
		}
		if (MenuInput::Confirm() || clicked) {
			nextScene_ = (cursor_ == kRetry) ? "Game" : "Title";
			fade_->StartFadeOut();
		}
	}
	break;
	case FadePhase::Faded:
		if (!nextScene_.empty()) {
			scene.SceneChange(nextScene_);
		}
		break;
	default:
		break;
	}
}

float Result::Progress(float startTime, float duration) const {
	return std::clamp((time_ - startTime) / (std::max)(duration, 0.0001f), 0.0f, 1.0f);
}

void Result::DrawRect(const Vector2& leftTop, const Vector2& size, const Vector4& color) {
	if (rectIndex_ >= rects_.size()) {
		auto sprite = GameContext::GetInstance().Asset().LoadSprite("Resources/Debug/white1x1.png");
		sprite->SetPivot({ 0.0f, 0.0f });
		rects_.push_back(std::move(sprite));
	}
	Sprite* sprite = rects_[rectIndex_++].get();
	sprite->SetPosition(leftTop);
	sprite->SetSize(size);
	sprite->SetColor(color);
	GameContext::GetInstance().Render().DrawSprite(sprite);
}

void Result::TextCenter(const std::string& text, float centerX, float y, float size, const Vector4& color) {
	auto& render = GameContext::GetInstance().Render();
	TextStyle style;
	style.size = size;
	style.color = color;
	style.outlineWidth = 3.0f;
	style.outlineColor = { 0.0f, 0.0f, 0.0f, color.w };
	Vector2 textSize = render.MeasureString(text, style);
	render.DrawString(text, { centerX - textSize.x * 0.5f, y }, style);
}

void Result::Draw() {
	if (!isSetup_) { return; }
	rectIndex_ = 0;

	// 画面を暗くする(少しずつ)
	const WindowConfig::UIRect screen = GameContext::GetInstance().GetUIVisibleRect();
	DrawRect(screen.origin, screen.size,
		{ 0.02f, 0.02f, 0.06f, 0.75f * EaseOutCubic(Progress(0.0f, 0.4f)) });

	DrawTitle();
	DrawRoute();
	DrawStats();
	DrawEquipment();
	DrawButtons();

	// 乱数シード(ボタンと一緒に出す)
	float seedAlpha = Progress(buttonTime_, 0.3f);
	if (seedAlpha > 0.0f) {
		Vector4 color = kSubTextColor;
		color.w = seedAlpha;
		TextCenter(std::format("シード: {}", RunRandom::Get().GetSeed()), 1160.0f, 690.0f, 18.0f, color);
	}
}

void Result::DrawTitle() {
	float t = Progress(kTitleTime, 0.45f);
	if (t <= 0.0f) { return; }
	// 大きいところから縮んで止まる
	float scale = 1.0f + 0.6f * (1.0f - EaseOutBack(t));
	Vector4 color = isCleared_ ? kClearColor : kGameOverColor;
	color.w = t;
	TextCenter(isCleared_ ? "CLEAR!" : "GAME OVER", kScreenCenterX, kTitleY - 10.0f * (scale - 1.0f) * 4.0f, 84.0f * scale, color);
}

void Result::DrawRoute() {
	if (time_ < kRouteTime) { return; }
	auto& render = GameContext::GetInstance().Render();

	int count = int(routeIcons_.size());
	float totalWidth = routeSpacing_ * float((std::max)(count - 1, 0));
	float startX = kScreenCenterX - totalWidth * 0.5f;
	float iconSize = (std::min)(kRouteIconSize, routeSpacing_ * 0.8f);

	// 見出し
	Vector4 label = kSubTextColor;
	label.w = Progress(kRouteTime, 0.3f);
	TextCenter(std::format("到達した深さ  {} / {}", deepest_, maxDepth_), kScreenCenterX, kRouteY - 70.0f, 24.0f, label);

	for (int i = 0; i < count; ++i) {
		float t = Progress(kRouteTime + kRouteIconInterval * float(i), 0.25f);
		if (t <= 0.0f) { break; }
		float x = startX + routeSpacing_ * float(i);

		// つなぐ線(前のアイコンから伸びる)
		if (i > 0) {
			float lineStart = x - routeSpacing_ + iconSize * 0.5f;
			float lineLength = (routeSpacing_ - iconSize) * EaseOutCubic(t);
			DrawRect({ lineStart, kRouteY - 1.5f }, { lineLength, 3.0f }, { 0.6f, 0.6f, 0.7f, t });
		}

		// ぽんと出る
		float size = iconSize * EaseOutBack(t);
		Sprite* icon = routeIcons_[i].get();
		icon->SetSize({ size, size });
		icon->SetPosition({ x, kRouteY });
		render.DrawSprite(icon);
	}

	// 倒れた部屋に印
	if (!isCleared_ && count > 0) {
		float t = Progress(kRouteTime + kRouteIconInterval * float(count) + 0.1f, 0.3f);
		if (t > 0.0f) {
			float x = startX + routeSpacing_ * float(count - 1);
			float size = iconSize * 0.6f * EaseOutBack(t);
			deathMark_->SetSize({ size, size });
			deathMark_->SetPosition({ x + iconSize * 0.45f, kRouteY - iconSize * 0.45f });
			render.DrawSprite(deathMark_.get());
		}
	}
}

void Result::DrawStats() {
	auto& render = GameContext::GetInstance().Render();
	for (size_t i = 0; i < stats_.size(); ++i) {
		float start = statsTime_ + kStatInterval * float(i);
		float appear = Progress(start, 0.25f);
		if (appear <= 0.0f) { break; }
		float count = EaseOutCubic(Progress(start, kCountUpTime));

		float y = kStatsY + kStatRowHeight * float(i);
		float slide = (1.0f - EaseOutCubic(appear)) * 30.0f;	// 左から滑り込む

		// 下線
		DrawRect({ kStatLabelX - slide, y + 38.0f }, { kStatValueRight - kStatLabelX, 1.0f }, { 1.0f, 1.0f, 1.0f, 0.15f * appear });

		TextStyle style;
		style.outlineWidth = 2.0f;
		style.outlineColor = { 0.0f, 0.0f, 0.0f, appear };
		style.size = 26.0f;
		style.color = { kSubTextColor.x, kSubTextColor.y, kSubTextColor.z, appear };
		render.DrawString(stats_[i].label, { kStatLabelX - slide, y }, style);

		// 数字は0から増える
		float value = stats_[i].value * count;
		std::string text;
		if (stats_[i].isTime) {
			int seconds = int(value);
			text = std::format("{:02}:{:02}", seconds / 60, seconds % 60);
		} else {
			text = std::format("{}", int(std::round(value)));
		}
		style.size = 32.0f;
		style.color = { kTextColor.x, kTextColor.y, kTextColor.z, appear };
		Vector2 size = render.MeasureString(text, style);
		render.DrawString(text, { kStatValueRight - size.x - slide, y - 4.0f }, style);
	}
}

void Result::DrawEquipment() {
	float t = Progress(equipmentTime_, 0.35f);
	if (t <= 0.0f) { return; }
	auto& render = GameContext::GetInstance().Render();

	Vector4 label = kSubTextColor;
	label.w = t;
	TextCenter("最後の装備", kScreenCenterX, kEquipmentY - 6.0f, 22.0f, label);

	// 武器(大きめ)とパッシブ(小さめ)を1列に並べる
	const float weaponSize = 64.0f;
	const float passiveSize = 44.0f;
	const float gap = 14.0f;
	float totalWidth = weaponSize * float(weaponIcons_.size()) + passiveSize * float(passiveIcons_.size())
		+ gap * float((std::max)(int(weaponIcons_.size() + passiveIcons_.size()) - 1, 0));
	if (!weaponIcons_.empty() && !passiveIcons_.empty()) { totalWidth += 24.0f; } // 武器とパッシブの間

	float x = kScreenCenterX - totalWidth * 0.5f;
	float y = kEquipmentY + 70.0f;
	float pop = EaseOutBack(t);
	for (auto& icon : weaponIcons_) {
		icon->SetSize({ weaponSize * pop, weaponSize * pop });
		icon->SetPosition({ x + weaponSize * 0.5f, y });
		render.DrawSprite(icon.get());
		x += weaponSize + gap;
	}
	if (!weaponIcons_.empty() && !passiveIcons_.empty()) { x += 24.0f; }
	for (Sprite* icon : passiveIcons_) {
		icon->SetSize({ passiveSize * pop, passiveSize * pop });
		icon->SetPosition({ x + passiveSize * 0.5f, y });
		render.DrawSprite(icon);
		x += passiveSize + gap;
	}
	if (weaponIcons_.empty() && passiveIcons_.empty()) {
		TextCenter("なし", kScreenCenterX, y - 12.0f, 22.0f, label);
	}
}

void Result::DrawButtons() {
	float t = Progress(buttonTime_, 0.3f);
	if (t <= 0.0f) { return; }

	const std::array<const char*, kButtonCount> names = { "もう一度", "タイトルへ" };
	for (int i = 0; i < kButtonCount; ++i) {
		Vector2 pos = { kScreenCenterX + (i == kRetry ? -kButtonSize.x - 20.0f : 20.0f), kButtonY + (1.0f - EaseOutCubic(t)) * 20.0f };
		bool selected = (i == cursor_) && time_ >= endTime_;
		DrawRect(pos, kButtonSize, { 1.0f, 1.0f, 1.0f, (selected ? 0.18f : 0.06f) * t });
		if (selected) {
			DrawRect({ pos.x, pos.y + kButtonSize.y - 4.0f }, { kButtonSize.x, 4.0f }, kAccentColor);
		}
		Vector4 color = selected ? kTextColor : kSubTextColor;
		color.w = t;
		TextCenter(names[i], pos.x + kButtonSize.x * 0.5f, pos.y + 12.0f, 32.0f, color);
	}
}

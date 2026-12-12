#include "TutorialUI.h"
#include "UI/UIStyle.h"
#include <Externals/nlohmann/json.hpp>
#include <algorithm>
#include <cstring>
#include <format>
#include <fstream>
#include <utility>
#include <Windows.h>

namespace {
	constexpr const char* kBackgroundTexture = "Resources/Debug/white1x1.png";

	// デバッグ出力(Visual Studioの出力ウィンドウ)
	void Log(const std::string& message) {
		OutputDebugStringA((message + "\n").c_str());
	}

	// データに書くアイコンの名前と、画像のマス
	constexpr std::pair<const char*, ControlIcons::Cell> kKeyIconTable[] = {
		{ "W", ControlIcons::kKeyW },
		{ "A", ControlIcons::kKeyA },
		{ "S", ControlIcons::kKeyS },
		{ "D", ControlIcons::kKeyD },
		{ "F", ControlIcons::kKeyF },
		{ "Space", ControlIcons::kKeySpace },
		{ "Tab", ControlIcons::kKeyTab },
		{ "MouseLeft", ControlIcons::kMouseLeft },
	};
	constexpr std::pair<const char*, ControlIcons::Cell> kPadIconTable[] = {
		{ "LeftStick", ControlIcons::kPadLeftStick },
		{ "A", ControlIcons::kPadA },
		{ "LT", ControlIcons::kPadLT },
		{ "RT", ControlIcons::kPadRT },
		{ "RB", ControlIcons::kPadRB },
	};

	template <size_t N>
	bool FindIcon(const std::pair<const char*, ControlIcons::Cell>(&table)[N], const std::string& name, ControlIcons::Cell& cell) {
		for (const auto& [iconName, iconCell] : table) {
			if (name == iconName) {
				cell = iconCell;
				return true;
			}
		}
		return false;
	}

	// 2つの色の間(t: 0でa、1でb)
	Vector4 LerpColor(const Vector4& a, const Vector4& b, float t) {
		return { a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t, a.w + (b.w - a.w) * t };
	}

	// 文字の色に、出てくるときの濃さをかける
	Vector4 WithAlpha(Vector4 color, float alpha) {
		color.w *= alpha;
		return color;
	}
}

TutorialUI::TutorialUI() {
	auto& asset = GameContext::GetInstance().Asset();
	for (size_t i = 0; i < kMaxIcons; ++i) {
		keyIconSprites_[i] = asset.LoadSprite(ControlIcons::kKeyboardTexture);
		keyIconSprites_[i]->SetPivot({ 0.0f, 0.0f });
		keyIconSprites_[i]->SetSize({ kIconSize, kIconSize });
		padIconSprites_[i] = asset.LoadSprite(ControlIcons::kPadTexture);
		padIconSprites_[i]->SetPivot({ 0.0f, 0.0f });
		padIconSprites_[i]->SetSize({ kIconSize, kIconSize });
	}
	background_ = asset.LoadSprite(kBackgroundTexture);
	background_->SetPivot({ 0.0f, 0.0f });

	Load();
}

bool TutorialUI::FindKeyIcon(const std::string& name, ControlIcons::Cell& cell) {
	return FindIcon(kKeyIconTable, name, cell);
}

bool TutorialUI::FindPadIcon(const std::string& name, ControlIcons::Cell& cell) {
	return FindIcon(kPadIconTable, name, cell);
}

void TutorialUI::Load() {
	std::ifstream file(kDataPath);
	if (!file.is_open()) {
		Log(std::format("[TutorialUI] Load: file not found: {}", kDataPath));
		return;
	}

	nlohmann::json j;
	try {
		file >> j;
	} catch (...) {
		// 壊れたファイルのときは、今の説明を残す
		Log(std::format("[TutorialUI] Load: parse error: {}", kDataPath));
		return;
	}
	if (!j.is_object()) { return; }

	// アイコンの名前の並びを、マスの並びにする(知らない名前は飛ばす)
	auto readIcons = [](const nlohmann::json& stage, const char* key, auto findIcon) {
		std::vector<ControlIcons::Cell> cells;
		if (!stage.contains(key) || !stage[key].is_array()) { return cells; }
		for (const auto& name : stage[key]) {
			if (!name.is_string()) { continue; }
			ControlIcons::Cell cell{};
			if (findIcon(name.get<std::string>(), cell)) {
				cells.push_back(cell);
			} else {
				Log(std::format("[TutorialUI] Load: unknown icon: {}", name.get<std::string>()));
			}
		}
		return cells;
	};

	for (size_t i = 0; i < stages_.size(); ++i) {
		const char* key = TutorialManager::StageKey(TutorialStage(i));
		StageText stage;
		if (j.contains(key) && j[key].is_object()) {
			const nlohmann::json& data = j[key];
			if (data.contains("text") && data["text"].is_string()) { stage.text = data["text"].get<std::string>(); }
			stage.keyIcons = readIcons(data, "keyIcons", FindKeyIcon);
			stage.padIcons = readIcons(data, "padIcons", FindPadIcon);
		}
		// 書いていない段階は、段階の名前を出す
		if (stage.text.empty()) { stage.text = TutorialManager::StageLabel(TutorialStage(i)); }
		stages_[i] = std::move(stage);
	}
}

void TutorialUI::Update(const TutorialManager& tutorial, float deltaTime) {
	const bool active = tutorial.IsActive();
	if (active && !isActive_) {
		// 始まったら読み直す
		Load();
		stage_ = tutorial.GetStage();
		appear_ = 0.0f;
		doneFlash_ = 0.0f;
	}
	isActive_ = active;
	if (!isActive_) { return; }

	// 段階が変わったら出し直す
	if (tutorial.GetStage() != stage_) {
		stage_ = tutorial.GetStage();
		appear_ = 0.0f;
		doneFlash_ = 1.0f;
	}
	appear_ = (std::min)(appear_ + deltaTime / kAppearTime, 1.0f);
	doneFlash_ = (std::max)(doneFlash_ - deltaTime / kDoneFlashTime, 0.0f);
}

void TutorialUI::Draw() {
	if (!isActive_) { return; }
	auto& ctx = GameContext::GetInstance();
	auto& render = ctx.Render();

	const StageText& stage = stages_[size_t(stage_)];
	const bool usePad = ctx.Input().gamepad.IsConnected();
	const std::vector<ControlIcons::Cell>& icons = usePad ? stage.padIcons : stage.keyIcons;
	auto& iconSprites = usePad ? padIconSprites_ : keyIconSprites_;
	const size_t iconCount = (std::min)(icons.size(), kMaxIcons);

	// 文をアイコンの前と後ろに分ける({icon} がなければ、アイコンを文の前に置く)
	std::string before;
	std::string after = stage.text;
	if (const size_t marker = stage.text.find(kIconMarker); marker != std::string::npos) {
		before = stage.text.substr(0, marker);
		after = stage.text.substr(marker + std::strlen(kIconMarker));
		if (iconCount == 0) {
			after = before + after;
			before.clear();
		}
	}

	// 出てくるときは、薄い所から上から下りてくる
	const float alpha = appear_;
	const float ease = 1.0f - (1.0f - appear_) * (1.0f - appear_);
	const float offsetY = -(1.0f - ease) * kAppearOffset;

	// 文字の見た目
	TextStyle headerStyle;
	headerStyle.size = kHeaderSize;
	headerStyle.color = WithAlpha(kHeaderColor, alpha);
	headerStyle.outlineWidth = UIStyle::kTextOutlineWidth;
	headerStyle.outlineColor = WithAlpha(headerStyle.outlineColor, alpha);
	TextStyle textStyle = headerStyle;
	textStyle.size = kTextSize;
	textStyle.color = WithAlpha(stage_ == TutorialStage::Clear ? kClearColor : UIStyle::kValueColor, alpha);

	// 見出し(終わったら段階の数は出さない)
	const int stageCount = int(TutorialStage::Clear);
	const std::string header = stage_ == TutorialStage::Clear
		? std::string("チュートリアル")
		: std::format("チュートリアル  {} / {}", int(stage_) + 1, stageCount);

	// 大きさを測る
	const Vector2 headerSize = render.MeasureString(header, headerStyle);
	const Vector2 beforeSize = before.empty() ? Vector2{} : render.MeasureString(before, textStyle);
	const Vector2 afterSize = after.empty() ? Vector2{} : render.MeasureString(after, textStyle);
	float iconsWidth = 0.0f;
	if (iconCount > 0) {
		iconsWidth = kIconSize * float(iconCount) + kIconGap * float(iconCount - 1);
		if (!before.empty()) { iconsWidth += kIconTextGap; }
		if (!after.empty()) { iconsWidth += kIconTextGap; }
	}
	const float lineWidth = beforeSize.x + iconsWidth + afterSize.x;
	const float lineHeight = (std::max)({ iconCount > 0 ? kIconSize : 0.0f, beforeSize.y, afterSize.y });

	// 枠(画面の上の中央)
	const float panelWidth = (std::max)(headerSize.x, lineWidth) + kPanelPadding * 2.0f;
	const float panelHeight = kPanelPadding * 2.0f + headerSize.y + kHeaderGap + lineHeight;
	const float centerX = ctx.GetUISize().x * 0.5f;
	const float top = kPanelTop + offsetY;
	background_->SetSize({ panelWidth, panelHeight });
	background_->SetPosition({ centerX - panelWidth * 0.5f, top });
	// 段階を終えた直後は緑に光らせる
	const Vector4 backgroundColor = LerpColor(kBackgroundColor, kDoneFlashColor, doneFlash_);
	background_->SetColor(WithAlpha(backgroundColor, alpha));
	render.DrawSprite(background_.get());

	// 見出し(中央そろえ)
	render.DrawString(header, { centerX - headerSize.x * 0.5f, top + kPanelPadding }, headerStyle);

	// 説明(アイコンと文を、縦の真ん中でそろえて1行に並べる)
	const float lineTop = top + kPanelPadding + headerSize.y + kHeaderGap;
	const float lineCenterY = lineTop + lineHeight * 0.5f;
	float x = centerX - lineWidth * 0.5f;
	if (!before.empty()) {
		render.DrawString(before, { x, lineCenterY - beforeSize.y * 0.5f }, textStyle);
		x += beforeSize.x + kIconTextGap;
	}
	for (size_t i = 0; i < iconCount; ++i) {
		Sprite* sprite = iconSprites[i].get();
		ControlIcons::SetCell(sprite, icons[i]);
		sprite->SetSize({ kIconSize, kIconSize });
		sprite->SetPosition({ x, lineCenterY - kIconSize * 0.5f });
		sprite->SetColor({ 1.0f, 1.0f, 1.0f, alpha });
		render.DrawSprite(sprite);
		x += kIconSize + (i + 1 < iconCount ? kIconGap : kIconTextGap);
	}
	if (!after.empty()) {
		render.DrawString(after, { x, lineCenterY - afterSize.y * 0.5f }, textStyle);
	}
}

#include "PauseMenu.h"
#include "Sound/SePlayer.h"
#include "Objects/Character/Player/Player.h"
#include "Objects/Weapon/Weapon.h"
#include "Objects/Item/Passive/Passive.h"
#include "Map/FloorManager/FloorManager.h"
#include "Map/FloorConfig.h"
#include "RunStats/RunStats.h"
#include "RunRandom/RunRandom.h"
#include "UI/Icons/UIIcons.h"
#include "UI/Icons/MenuInput.h"
#include "Sound/SoundSettings.h"
#include <algorithm>
#include <cmath>
#include <format>

namespace {
	// 数値の文字列(整数なら小数点なし)
	std::string FormatNumber(float value) {
		float rounded = std::round(value * 10.0f) / 10.0f;
		if (std::fabs(rounded - std::round(rounded)) < 0.001f) {
			return std::format("{}", int(std::round(rounded)));
		}
		return std::format("{:.1f}", rounded);
	}
}

PauseMenu::PauseMenu(Player* player, FloorManager* floorManager)
	: player_(player), floorManager_(floorManager) {
}

void PauseMenu::Open() {
	auto& asset = GameContext::GetInstance().Asset();

	isOpen_ = true;
	time_ = 0.0f;
	cursor_ = kResume;
	confirming_ = false;

	// 通った部屋のアイコン
	routeIcons_.clear();
	for (RoomType type : RunStats::Get().route) {
		auto icon = asset.LoadSprite(UIIcons::RoomIconPath(type));
		icon->SetPivot({ 0.5f, 0.5f });
		icon->SetSize({ kRouteIconSize, kRouteIconSize });
		icon->SetColor(UIIcons::RoomIconColor(type));
		routeIcons_.push_back(std::move(icon));
	}

	// 武器のアイコン
	std::array<Weapon*, 2> weapons = { player_->GetWeapon(), player_->GetSubWeapon() };
	for (size_t i = 0; i < weapons.size(); ++i) {
		weaponIcons_[i].reset();
		if (!weapons[i]) { continue; }
		weaponIcons_[i] = std::make_unique<WeaponIconSprite>();
		weaponIcons_[i]->SetWeapon(weapons[i]->GetData());
		weaponIcons_[i]->SetPivot({ 0.5f, 0.5f });
		weaponIcons_[i]->SetSize({ kWeaponIconSize, kWeaponIconSize });
		weaponIcons_[i]->SetColor(UIIcons::RarityColor(weapons[i]->GetData().rarity));
	}

	// パッシブのアイコン(元の位置・大きさを覚えておく)
	passiveIcons_.clear();
	for (Passive* passive : player_->GetPassives()) {
		Sprite* sprite = passive->GetSprite();
		passiveIcons_.push_back({ sprite, sprite->GetPosition(), sprite->GetSize() });
	}
}

void PauseMenu::Close() {
	// 変えた音量を保存する
	SoundSettings::Get().Save();

	for (auto& icon : passiveIcons_) {
		icon.sprite->SetPosition(icon.pos);
		icon.sprite->SetSize(icon.size);
	}
	passiveIcons_.clear();
	isOpen_ = false;
}

Vector2 PauseMenu::ConfirmOptionPos(int index) const {
	const float width = kConfirmOptionSize.x;
	float x = kConfirmPos.x + kConfirmSize.x * 0.5f + (index == 0 ? -width - kConfirmOptionGap : kConfirmOptionGap);
	return { x, kConfirmPos.y + kConfirmOptionY };
}

PauseMenu::Action PauseMenu::Update() {
	if (!isOpen_) { return Action::None; }
	time_ += GameContext::GetInstance().GetDeltatime();

	const Vector2 optionSize = kConfirmOptionSize;

	// ---- 確認中 ----
	if (confirming_) {
		if (MenuInput::Horizontal() != 0) {
			confirmCursor_ = 1 - confirmCursor_;
		}
		bool clicked = false;
		for (int i = 0; i < 2; ++i) {
			if (MenuInput::MouseIn(ConfirmOptionPos(i), optionSize)) {
				if (MenuInput::MouseMoved()) { confirmCursor_ = i; }
				if (MenuInput::Click()) { confirmCursor_ = i; clicked = true; }
			}
		}

		if (MenuInput::Cancel()) {
			confirming_ = false;
		} else if (MenuInput::Confirm() || clicked) {
			if (confirmCursor_ == 0) {
				Action action = (cursor_ == kRestart) ? Action::Restart : Action::Title;
				Close();
				return action;
			}
			confirming_ = false;
		}
		return Action::None;
	}

	// ---- 項目の選択 ----
	int move = MenuInput::Vertical();
	if (move != 0) {
		cursor_ = (cursor_ + move + kItemCount) % kItemCount;
	}
	// 音量は左右で変える
	if (IsVolumeItem(cursor_)) {
		if (int step = MenuInput::Horizontal(); step != 0) {
			StepVolume(cursor_, step);
		}
	}
	bool clicked = false;
	for (int i = 0; i < kItemCount; ++i) {
		if (MenuInput::MouseIn(ItemPos(i), kItemSize)) {
			if (MenuInput::MouseMoved()) { cursor_ = i; }
			if (MenuInput::Click()) {
				cursor_ = i;
				if (IsVolumeItem(i)) {
					// 「<」「>」を押したら音量を変える(項目のほかの所は選ぶだけ)
					for (int step : { -1, 1 }) {
						if (MenuInput::MouseIn(VolumeArrowPos(i, step), kVolumeArrowSize)) { StepVolume(i, step); }
					}
				} else {
					clicked = true;
				}
			}
		}
	}

	// 閉じる
	if (MenuInput::PauseToggle() || MenuInput::Cancel()) {
		Close();
		return Action::Resume;
	}

	if ((MenuInput::Confirm() || clicked) && !IsVolumeItem(cursor_)) {
		if (cursor_ == kResume) {
			Close();
			return Action::Resume;
		}
		// リスタート・タイトルへは確認する(最初は「いいえ」)
		confirming_ = true;
		confirmCursor_ = 1;
	}
	return Action::None;
}

void PauseMenu::DrawRect(const Vector2& leftTop, const Vector2& size, const Vector4& color) {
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

Vector2 PauseMenu::Text(const std::string& text, const Vector2& pos, float size, const Vector4& color, float maxWidth) {
	auto& render = GameContext::GetInstance().Render();
	TextStyle style;
	style.size = size;
	style.color = color;
	style.outlineWidth = 2.0f;
	style.maxWidth = maxWidth;
	render.DrawString(text, pos, style);
	return render.MeasureString(text, style);
}

void PauseMenu::Draw() {
	if (!isOpen_) { return; }
	rectIndex_ = 0;

	// 画面を暗くする
	const WindowConfig::UIRect screen = GameContext::GetInstance().GetUIVisibleRect();
	DrawRect(screen.origin, screen.size, kOverlayColor);

	DrawMenu();
	DrawInfo();
	if (confirming_) {
		DrawConfirm();
	}
}

void PauseMenu::DrawMenu() {
	Text("PAUSE", { kMenuX, 110.0f }, 72.0f, kTextColor);

	for (int i = 0; i < kItemCount; ++i) {
		Vector2 pos = ItemPos(i);
		bool selected = (i == cursor_);
		if (selected) {
			// 選択中: 背景と左の線(少し脈打つ)
			float pulse = 0.5f + 0.5f * std::sin(time_ * 5.0f);
			DrawRect(pos, kItemSize, { 1.0f, 1.0f, 1.0f, 0.10f + 0.05f * pulse });
			DrawRect(pos, { 6.0f, kItemSize.y }, kAccentColor);
		}
		Vector4 color = selected ? kTextColor : kSubTextColor;
		Text(kItemNames[i], { pos.x + 24.0f, pos.y + (kItemSize.y - kItemFontSize) * 0.5f - 2.0f }, kItemFontSize, color);
		if (IsVolumeItem(i)) {
			DrawVolume(i, color);
		}
	}

	Text("Esc / B : 再開    ← → : 音量", { kMenuX, 640.0f }, 20.0f, kSubTextColor);
	// 乱数シード(同じ展開を再現するとき用)
	Text(std::format("シード: {}", RunRandom::Get().GetSeed()), { kMenuX, 672.0f }, 18.0f, kSubTextColor);
}

void PauseMenu::StepVolume(int item, int step) {
	auto& settings = SoundSettings::Get();
	const SoundCategory category = VolumeCategory(item);
	const float before = settings.GetVolume(category);
	settings.StepVolume(category, step);
	// 効果音は、変えた大きさで鳴らして確かめられるように
	if (category == SoundCategory::SE && settings.GetVolume(category) != before) {
		SePlayer::Play(kVolumeCheckSound);
	}
}

void PauseMenu::DrawVolume(int item, const Vector4& color) {
	const Vector2 pos = ItemPos(item);
	const float textY = pos.y + (kItemSize.y - kVolumeArrowFontSize) * 0.5f - 2.0f;
	Text("<", { VolumeArrowPos(item, -1).x + kVolumeArrowPadding, textY }, kVolumeArrowFontSize, color);
	Text(">", { VolumeArrowPos(item, 1).x + kVolumeArrowPadding, textY }, kVolumeArrowFontSize, color);

	// 目盛り(1段階で1つ)
	const int segmentCount = int(std::round(SoundSettings::kMaxVolume / SoundSettings::kVolumeStep));
	const int filled = int(std::round(SoundSettings::Get().GetVolume(VolumeCategory(item)) / SoundSettings::kVolumeStep));
	const float segmentY = pos.y + (kItemSize.y - kVolumeSegmentSize.y) * 0.5f;
	for (int i = 0; i < segmentCount; ++i) {
		const float x = pos.x + kVolumeBarX + (kVolumeSegmentSize.x + kVolumeSegmentGap) * float(i);
		DrawRect({ x, segmentY }, kVolumeSegmentSize, i < filled ? kAccentColor : kVolumeEmptyColor);
	}
}

void PauseMenu::DrawInfo() {
	DrawRect(kPanelPos, kPanelSize, kPanelColor);
	const float left = kPanelPos.x + kPanelPadding;
	const float right = kPanelPos.x + kPanelSize.x - kPanelPadding;
	const float bottom = kPanelPos.y + kPanelSize.y - kPanelPadding;
	const float textWidth = right - left;
	float y = kPanelPos.y + kPanelPadding;

	// ---- 進行状況 ----
	Text("進行状況", { left, y }, 24.0f, kAccentColor);
	std::string progress = std::format("深さ {} / {}    今の部屋: {}",
		floorManager_->GetCurrentDepth(), floorManager_->GetMaxDepth(), RoomTypeLabel(floorManager_->GetCurrentType()));
	Text(progress, { left + 130.0f, y + 2.0f }, 22.0f, kTextColor);
	y += 40.0f;

	// 通った部屋(入りきらないときは新しい方を出す)
	int maxIcons = int(textWidth / kRouteIconSpacing);
	int start = (std::max)(0, int(routeIcons_.size()) - maxIcons);
	for (int i = start; i < int(routeIcons_.size()); ++i) {
		float x = left + kRouteIconSize * 0.5f + kRouteIconSpacing * float(i - start);
		if (i > start) {
			DrawRect({ x - kRouteIconSpacing + kRouteIconSize * 0.5f, y + kRouteIconSize * 0.5f - 1.0f },
				{ kRouteIconSpacing - kRouteIconSize, 2.0f }, kSubTextColor);
		}
		routeIcons_[i]->SetPosition({ x, y + kRouteIconSize * 0.5f });
		GameContext::GetInstance().Render().DrawSprite(routeIcons_[i].get());
	}
	y += kRouteIconSize + 24.0f;

	// ---- 武器 ----
	Text("武器", { left, y }, 24.0f, kAccentColor);
	y += 36.0f;
	std::array<Weapon*, 2> weapons = { player_->GetWeapon(), player_->GetSubWeapon() };
	std::array<const char*, 2> slotNames = { "メイン", "サブ" };
	for (size_t i = 0; i < weapons.size(); ++i) {
		if (!weapons[i]) { continue; }
		const WeaponData& data = weapons[i]->GetData();

		if (weaponIcons_[i]) {
			weaponIcons_[i]->SetPosition({ left + kWeaponIconSize * 0.5f, y + kWeaponIconSize * 0.5f });
			weaponIcons_[i]->Draw();
		}
		float textX = left + kWeaponIconSize + 16.0f;
		Vector2 slotSize = Text(slotNames[i], { textX, y + 4.0f }, 18.0f, kSubTextColor);
		Text(data.GetDisplayName(), { textX + slotSize.x + 10.0f, y }, 26.0f, UIIcons::RarityColor(data.rarity));
		std::string stats = std::format("ダメージ {}   弾数 {}   リロード(1発) {:.2f}s",
			FormatNumber(data.bullet.damage), int(std::floor(data.stats.maxCharge)), data.stats.chargeTime);
		Text(stats, { textX, y + 32.0f }, 18.0f, kTextColor);
		float rowHeight = kWeaponIconSize;
		if (!data.description.empty()) {
			Vector2 descSize = Text(data.description, { textX, y + 56.0f }, 17.0f, kSubTextColor, right - textX);
			rowHeight = (std::max)(rowHeight, 56.0f + descSize.y);
		}
		y += rowHeight + 14.0f;
	}

	// ---- パッシブ ----
	Text("パッシブ", { left, y }, 24.0f, kAccentColor);
	y += 36.0f;
	if (passiveIcons_.empty()) {
		Text("なし", { left, y }, 20.0f, kSubTextColor);
		return;
	}
	auto passives = player_->GetPassives();
	for (size_t i = 0; i < passives.size() && i < passiveIcons_.size(); ++i) {
		// 入りきらないときは残りの数だけ出す
		if (y + kPassiveIconSize > bottom) {
			Text(std::format("ほか {} 個", passives.size() - i), { left, y }, 18.0f, kSubTextColor);
			break;
		}
		Sprite* sprite = passiveIcons_[i].sprite;
		sprite->SetSize({ kPassiveIconSize, kPassiveIconSize });
		sprite->SetPosition({ left + kPassiveIconSize * 0.5f, y + kPassiveIconSize * 0.5f });
		GameContext::GetInstance().Render().DrawSprite(sprite);

		float textX = left + kPassiveIconSize + 16.0f;
		// 名前
		float textY = y;
		const std::string& name = passives[i]->GetName();
		if (!name.empty()) {
			Vector2 nameSize = Text(name, { textX, textY }, 22.0f, UIIcons::RarityColor(Rarity::Rare));
			textY += nameSize.y + 2.0f;
		}
		// 説明
		const std::string& desc = passives[i]->GetDescription();
		Vector2 descSize = Text(desc.empty() ? std::string("(説明なし)") : desc, { textX, textY + 2.0f }, 18.0f, kTextColor, right - textX);
		float textHeight = (textY - y) + descSize.y + 8.0f;
		y += (std::max)(kPassiveIconSize, textHeight) + 8.0f;
	}
}

void PauseMenu::DrawConfirm() {
	// 後ろをさらに暗くする
	const WindowConfig::UIRect screen = GameContext::GetInstance().GetUIVisibleRect();
	DrawRect(screen.origin, screen.size, kConfirmDimColor);

	const Vector2 boxPos = kConfirmPos;
	DrawRect(boxPos, kConfirmSize, kConfirmBoxColor);
	DrawRect(boxPos, { kConfirmSize.x, kConfirmTopLine }, kAccentColor);

	auto& render = GameContext::GetInstance().Render();
	std::string message = (cursor_ == kRestart) ? "リスタートしますか？" : "タイトルに戻りますか？";
	TextStyle style;
	style.size = kConfirmMessageSize;
	Vector2 size = render.MeasureString(message, style);
	Text(message, { boxPos.x + (kConfirmSize.x - size.x) * 0.5f, boxPos.y + kConfirmMessageY }, kConfirmMessageSize, kTextColor);

	std::string note = "このランの進行は失われます";
	style.size = kConfirmNoteSize;
	size = render.MeasureString(note, style);
	Text(note, { boxPos.x + (kConfirmSize.x - size.x) * 0.5f, boxPos.y + kConfirmNoteY }, kConfirmNoteSize, kSubTextColor);

	const std::array<const char*, 2> options = { "はい", "いいえ" };
	const Vector2 optionSize = kConfirmOptionSize;
	for (int i = 0; i < int(options.size()); ++i) {
		Vector2 pos = ConfirmOptionPos(i);
		bool selected = (i == confirmCursor_);
		DrawRect(pos, optionSize, selected ? kOptionSelectedColor : kOptionColor);
		if (selected) {
			DrawRect({ pos.x, pos.y + optionSize.y - kConfirmOptionLine }, { optionSize.x, kConfirmOptionLine }, kAccentColor);
		}
		style.size = kConfirmOptionFontSize;
		size = render.MeasureString(options[i], style);
		Text(options[i], { pos.x + (optionSize.x - size.x) * 0.5f, pos.y + (optionSize.y - size.y) * 0.5f }, kConfirmOptionFontSize,
			selected ? kTextColor : kSubTextColor);
	}
}

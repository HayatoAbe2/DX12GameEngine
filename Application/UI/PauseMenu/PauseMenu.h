#pragma once
#include "Engine/App/WindowConfig.h"
#include "GameCommon.h"
#include "UI/Icons/WeaponIcons.h"
#include "Sound/SoundSettings.h"
#include <array>
#include <string>
#include <vector>

class Player;
class FloorManager;

/// <summary>
/// ポーズメニュー
/// 左: 再開・音量(BGM・効果音)・リスタート・タイトルへ  右: 進行状況・武器・パッシブの説明
/// </summary>
class PauseMenu {
public:
	// 選ばれた操作
	enum class Action {
		None,
		Resume,		// 再開
		Restart,	// このランをやり直す
		Title,		// タイトルへ
	};

	PauseMenu(Player* player, FloorManager* floorManager);

	// 開く(表示内容をそのときの状態で作る)
	void Open();
	// 入力を処理して、選ばれた操作を返す
	Action Update();
	void Draw();

private:
	enum Item { kResume, kBgmVolume, kSeVolume, kRestart, kTitle, kItemCount };

	// 音量の項目なら、その音の種類を返す
	static bool IsVolumeItem(int item) { return item == kBgmVolume || item == kSeVolume; }
	static SoundCategory VolumeCategory(int item) { return item == kBgmVolume ? SoundCategory::BGM : SoundCategory::SE; }
	// 音量を1段階変える(効果音なら、大きさが分かるよう鳴らす)
	void StepVolume(int item, int step);

	// 閉じる(パッシブのアイコンを元の位置に戻す)
	void Close();

	void DrawMenu();
	void DrawInfo();
	void DrawConfirm();
	// 音量の項目の「<」・目盛り・「>」
	void DrawVolume(int item, const Vector4& color);

	// 塗りつぶした四角を描く(1フレームに何個でも描けるよう、スプライトを使い回す)
	void DrawRect(const Vector2& leftTop, const Vector2& size, const Vector4& color);
	// 文字を描く(左上指定)。描いた大きさを返す
	Vector2 Text(const std::string& text, const Vector2& pos, float size, const Vector4& color, float maxWidth = 0.0f);

	// 項目の矩形
	Vector2 ItemPos(int index) const { return { kMenuX, kMenuY + kItemSpacing * index }; }
	// 音量の「<」「>」の左上(step: -1 なら「<」、+1 なら「>」)
	Vector2 VolumeArrowPos(int item, int step) const {
		return { ItemPos(item).x + (step < 0 ? kVolumeDownX : kVolumeUpX), ItemPos(item).y };
	}
	// 確認の選択肢の矩形(0:はい 1:いいえ)
	Vector2 ConfirmOptionPos(int index) const;

	Player* player_ = nullptr;
	FloorManager* floorManager_ = nullptr;

	bool isOpen_ = false;
	float time_ = 0.0f;
	int cursor_ = kResume;

	// 確認(リスタート・タイトルへ)
	bool confirming_ = false;
	int confirmCursor_ = 1;	// 0:はい 1:いいえ

	// 四角用のスプライト
	std::vector<std::unique_ptr<Sprite>> rects_;
	size_t rectIndex_ = 0;

	// 通った部屋のアイコン
	std::vector<std::unique_ptr<Sprite>> routeIcons_;
	// 武器のアイコン(メイン・サブ)
	std::array<std::unique_ptr<WeaponIconSprite>, 2> weaponIcons_;
	// パッシブのアイコン(プレイヤーのものを借りるので、閉じたら元に戻す)
	struct BorrowedSprite {
		Sprite* sprite = nullptr;
		Vector2 pos{};
		Vector2 size{};
	};
	std::vector<BorrowedSprite> passiveIcons_;

	// ---- レイアウト ----
	static constexpr std::array<const char*, kItemCount> kItemNames = { "再開", "BGM", "効果音", "リスタート", "タイトルへ" };
	static constexpr float kMenuX = 90.0f;
	static constexpr float kMenuY = 250.0f;
	static constexpr float kItemSpacing = 78.0f;
	static constexpr Vector2 kItemSize = { 360.0f, 60.0f };
	static constexpr float kItemFontSize = 38.0f;

	// ---- 音量の項目(位置は項目の左端から) ----
	static constexpr float kVolumeDownX = 148.0f;		// 「<」
	static constexpr float kVolumeUpX = 314.0f;			// 「>」
	static constexpr Vector2 kVolumeArrowSize = { 36.0f, 60.0f };	// 「<」「>」のクリックできる大きさ
	static constexpr float kVolumeArrowFontSize = 32.0f;
	static constexpr float kVolumeArrowPadding = 10.0f;	// 「<」「>」の枠の左から文字まで
	static constexpr const wchar_t* kVolumeCheckSound = L"Resources/Sounds/SE/press.mp3";	// 効果音の音量を変えたときに鳴らす
	static constexpr float kVolumeBarX = 188.0f;		// 目盛りの左端
	static constexpr Vector2 kVolumeSegmentSize = { 9.0f, 24.0f };	// 目盛り1つの大きさ
	static constexpr float kVolumeSegmentGap = 3.0f;	// 目盛りの間

	static constexpr Vector2 kPanelPos = { 470.0f, 60.0f };
	static constexpr Vector2 kPanelSize = { 760.0f, 600.0f };
	static constexpr float kPanelPadding = 28.0f;
	static constexpr float kRouteIconSize = 34.0f;
	static constexpr float kRouteIconSpacing = 42.0f;
	static constexpr float kWeaponIconSize = 72.0f;
	static constexpr float kPassiveIconSize = 44.0f;

	// ---- 確認(リスタート・タイトルへ) ----
	static constexpr Vector2 kConfirmSize = { 520.0f, 210.0f };
	static constexpr Vector2 kConfirmPos = {	// 画面の中央
		(WindowConfig::kSize.x - kConfirmSize.x) * 0.5f,
		(WindowConfig::kSize.y - kConfirmSize.y) * 0.5f };
	static constexpr Vector2 kConfirmOptionSize = { 160.0f, 52.0f };	// 「はい」「いいえ」の大きさ
	static constexpr float kConfirmOptionGap = 20.0f;		// 中央から「はい」「いいえ」までの間
	static constexpr float kConfirmOptionY = 128.0f;		// 枠の上端から「はい」「いいえ」まで
	static constexpr float kConfirmOptionLine = 3.0f;		// 選択中の下線の太さ
	static constexpr float kConfirmTopLine = 4.0f;			// 枠の上の線の太さ
	static constexpr float kConfirmMessageSize = 30.0f;
	static constexpr float kConfirmMessageY = 34.0f;
	static constexpr float kConfirmNoteSize = 18.0f;
	static constexpr float kConfirmNoteY = 80.0f;
	static constexpr float kConfirmOptionFontSize = 28.0f;

	// ---- 色 ----
	static constexpr Vector4 kTextColor = { 1.0f, 1.0f, 1.0f, 1.0f };
	static constexpr Vector4 kSubTextColor = { 0.72f, 0.72f, 0.8f, 1.0f };
	static constexpr Vector4 kAccentColor = { 0.55f, 0.75f, 1.0f, 1.0f };
	static constexpr Vector4 kOverlayColor = { 0.02f, 0.02f, 0.06f, 0.6f };
	static constexpr Vector4 kPanelColor = { 0.06f, 0.06f, 0.12f, 0.85f };
	static constexpr Vector4 kConfirmDimColor = { 0.0f, 0.0f, 0.0f, 0.4f };		// 確認中、後ろをさらに暗くする
	static constexpr Vector4 kConfirmBoxColor = { 0.08f, 0.08f, 0.15f, 0.97f };
	static constexpr Vector4 kOptionSelectedColor = { 1.0f, 1.0f, 1.0f, 0.18f };
	static constexpr Vector4 kOptionColor = { 1.0f, 1.0f, 1.0f, 0.05f };
	static constexpr Vector4 kVolumeEmptyColor = { 1.0f, 1.0f, 1.0f, 0.15f };	// 音量の目盛り(空いているところ)
};

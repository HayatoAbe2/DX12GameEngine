#pragma once
#include "GameCommon.h"
#include <array>
#include <memory>

class BurnStatus;
class FreezeStatus;

/// <summary>
/// 状態異常のアイコン(キャラクターの頭上。複数あるときは横に並べる)
/// 溜まっている間: 暗いアイコンの上に、溜まった割合だけ下から明るいアイコンを重ねる
/// 発動した瞬間: 大きく光る。発動している間: 残り時間に合わせて減っていく(炎上は脈打つ)
/// ※ スプライトは描画のたびに位置を書き換えるので、キャラクターごとに1つ持つ
/// </summary>
class StatusIconUI {
public:
	StatusIconUI();

	// 画像を先に読み込んでおく(シーンの初期化で呼ぶ。プレイ中に初めて読み込むと表示されないことがあるため)
	static void Preload();

	// worldPos: キャラクターの位置、radius: キャラクターの半径(画面上でその分上に出す)
	void Draw(const Vector3& worldPos, float radius, const BurnStatus& burn, const FreezeStatus& freeze);

private:
	enum Kind { kBurn, kFreeze, kKindCount };

	// 種類ごとの見た目
	struct Style {
		const char* texture;
		Vector4 buildupColor;	// 溜まった部分
		Vector4 activeColor;	// 発動している間
		float pulseScale;		// 発動している間の脈打つ大きさ
	};
	static constexpr std::array<Style, kKindCount> kStyles = { {
		{ "Resources/Images/UI/Icons/fire.png", { 1.0f, 0.75f, 0.3f, 1.0f }, { 1.0f, 0.4f, 0.1f, 1.0f }, 0.1f },
		{ "Resources/Images/UI/Icons/snowflake.png", { 0.65f, 0.9f, 1.0f, 1.0f }, { 0.25f, 0.7f, 1.0f, 1.0f }, 0.0f },
	} };

	// 今の状態
	struct View {
		bool isVisible = false;
		bool isActive = false;		// 発動しているか
		float rate = 0.0f;			// 溜まり具合、または残り時間の割合(0~1)
		float activeTime = 0.0f;	// 発動してからの時間(秒)
	};

	// アイコン1つ
	struct Icon {
		std::unique_ptr<Sprite> back;
		std::unique_ptr<Sprite> fill;
	};
	std::array<Icon, kKindCount> icons_;

	void DrawIcon(Kind kind, const View& view, const Vector2& center);

	// 位置(真上から見下ろすカメラなので、高さではなく画面上でずらす)
	static constexpr float kIconGap = 6.0f;			// キャラクターの上端とアイコンの間(px)
	static constexpr float kIconSize = 36.0f;		// アイコンの大きさ(px)
	static constexpr float kIconSpacing = 40.0f;	// 並べるときの間隔(px)
	static constexpr Vector4 kBackColor = { 0.08f, 0.08f, 0.08f, 0.9f };	// 溜まっていない部分
	static constexpr float kFlashTime = 0.3f;		// 発動した瞬間に大きく光る時間(秒)
	static constexpr float kFlashScale = 0.9f;		// 発動した瞬間の大きさの増加分
	static constexpr float kPulseSpeed = 12.0f;		// 脈打つ速さ
};

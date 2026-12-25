#pragma once
#include "GameCommon.h"
#include "Engine/App/WindowConfig.h"
#include <Objects/Weapon/Weapon.h>
#include "UI/Icons/WeaponIcons.h"
#include <array>
#include <string>

/// <summary>
/// 武器の基本性能を表示(落ちている武器の前に立ったとき、画面下から出てくる)
/// </summary>
class WeaponSummaryUI {
public:
	WeaponSummaryUI();
	void Update(const WeaponData& data); // 該当物ありのとき
	void Update(); // 該当物なしのとき
	void Draw();

private:
	// 表示内容を武器データから作る
	void SetContents(const WeaponData& data);
	// 出入りのアニメーション
	void UpdateSlide();
	// 数値の文字列(整数なら小数点なし)
	static std::string FormatNumber(float value);

	// 枠(画像サイズ 620x240)
	std::unique_ptr<Sprite> frame_;
	static constexpr Vector2 kFrameSize = { 620.0f, 240.0f };

	// 武器アイコン
	std::unique_ptr<WeaponIconSprite> icon_;

	// 表示する文字列
	struct StatText {
		std::string label;
		std::string value;
	};
	enum StatIndex { kDamage, kBullet, kReload, kStatCount };
	std::array<StatText, kStatCount> stats_;
	std::string description_;
	std::string name_;
	std::string spreadText_;	// ブレ(撃つ向き・置く位置のずれ)
	// 状態異常の蓄積(武器が持っているものだけ)
	struct StatusText {
		std::string text;
		Vector4 color;
	};
	std::vector<StatusText> statusTexts_;
	Vector4 nameColor_ = { 0.0f,0.0f,0.0f,1.0f };

	// ---- レイアウト(枠の左上からの位置px。枠画像に合わせている) ----
	// 画面
	static constexpr float kScreenWidth = WindowConfig::kSize.x;
	static constexpr float kScreenHeight = WindowConfig::kSize.y;
	static constexpr float kBottomMargin = 0.0f;	// 表示中の画面下との隙間
	static constexpr float kHiddenOffset = 8.0f;	// 隠れているとき、画面下からさらに下げる量
	// アイコン(枠の中心と大きさ)
	static constexpr Vector2 kIconCenter = { 74.0f, 74.0f };
	static constexpr float kIconSize = 96.0f;
	// ステータス(項目ごとの左端x)
	static constexpr std::array<float, kStatCount> kStatX = { 150.0f, 330.0f, 450.0f };
	static constexpr float kLabelY = 30.0f;
	static constexpr float kValueY = 62.0f;
	static constexpr float kLabelFontSize = 22.0f;
	static constexpr float kValueFontSize = 38.0f;
	// 武器名(ステータスの下)
	static constexpr Vector2 kNamePos = { 150.0f, 106.0f };
	static constexpr float kNameFontSize = 28.0f;
	// ブレ(武器名と同じ段の右側。ステータスの段には入りきらないため)
	static constexpr Vector2 kSpreadLabelPos = { 450.0f, 112.0f };
	static constexpr Vector2 kSpreadValuePos = { 508.0f, 106.0f };
	static constexpr float kSpreadValueFontSize = 28.0f;
	// 状態異常の蓄積(アイコンの下)
	static constexpr Vector2 kStatusPos = { 24.0f, 126.0f };
	static constexpr float kStatusFontSize = 22.0f;
	static constexpr Vector2 kStatusSpacing = { 130.0f, 10.0f };	// 2つ目以降のずらし幅(武器名と重ならないよう少し下げる)
	static constexpr Vector4 kBurnTextColor = { 0.8f, 0.3f, 0.0f, 1.0f };
	static constexpr Vector4 kFreezeTextColor = { 0.0f, 0.4f, 0.8f, 1.0f };
	// 説明
	static constexpr Vector2 kDescriptionPos = { 24.0f, 160.0f };
	static constexpr float kDescriptionFontSize = 24.0f;
	static constexpr float kDescriptionMaxWidth = 572.0f;
	// 文字色
	static constexpr Vector4 kTextColor = { 0.0f, 0.0f, 0.0f, 1.0f };
	static constexpr Vector4 kLabelColor = { 0.3f, 0.3f, 0.3f, 1.0f };

	// ---- アニメーション ----
	static constexpr float kSlideDuration = 0.2f;	// 出入りにかかる時間(秒)
	float slide_ = 0.0f;	// 0:隠れている 1:表示中

	bool isActive_ = false;
};

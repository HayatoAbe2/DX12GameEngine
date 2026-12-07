#pragma once
#include "GameCommon.h"
#include "Fade/Fade.h"
#include "UI/Icons/WeaponIcons.h"
#include <array>
#include <string>
#include <vector>

class FloorManager;
class Player;

/// <summary>
/// リザルト画面(ランの記録)
/// 見出し → 通った部屋 → 記録の数字 → 最後の装備 → ボタン の順に出てくる
/// 決定ボタンを押すと演出を飛ばせる
/// </summary>
class Result {
public:
	Result(Fade* fade);

	void Update(FloorManager* floor, Player* player);
	void Draw();

private:
	// 表示内容を作る(リザルトが始まったとき1回)
	void Setup(Player* player);

	// 塗りつぶした四角(スプライトを使い回す)
	void DrawRect(const Vector2& leftTop, const Vector2& size, const Vector4& color);
	// 中央ぞろえの文字
	void TextCenter(const std::string& text, float centerX, float y, float size, const Vector4& color);
	// 各部分が出始める時刻からの進み具合(0～1)
	float Progress(float startTime, float duration) const;

	void DrawTitle();
	void DrawRoute();
	void DrawStats();
	void DrawEquipment();
	void DrawButtons();

	Fade* fade_ = nullptr;

	bool isSetup_ = false;
	float time_ = 0.0f;		// 演出の経過時間(秒)
	bool isCleared_ = false;

	// ボタン
	enum Button { kRetry, kTitle, kButtonCount };
	int cursor_ = kRetry;
	std::string nextScene_;	// 決定したら移る先

	// 四角用のスプライト
	std::vector<std::unique_ptr<Sprite>> rects_;
	size_t rectIndex_ = 0;

	// 通った部屋
	std::vector<std::unique_ptr<Sprite>> routeIcons_;
	std::unique_ptr<Sprite> deathMark_;		// 倒れた部屋の印
	float routeSpacing_ = 64.0f;
	int deepest_ = 0;
	int maxDepth_ = 0;

	// 記録
	struct StatRow {
		std::string label;
		float value = 0.0f;
		bool isTime = false;	// mm:ss で表示
	};
	std::vector<StatRow> stats_;

	// 最後の装備
	std::vector<std::unique_ptr<WeaponIconSprite>> weaponIcons_;
	std::vector<Sprite*> passiveIcons_;	// プレイヤーのものを借りる(リザルト後は使わない)

	// ---- 演出の時刻(秒) ----
	static constexpr float kTitleTime = 0.0f;
	static constexpr float kRouteTime = 0.5f;
	static constexpr float kRouteIconInterval = 0.07f;	// 部屋アイコンが1つずつ出る間隔
	static constexpr float kStatInterval = 0.25f;		// 記録が1行ずつ出る間隔
	static constexpr float kCountUpTime = 0.6f;			// 数字が増えきるまで
	float statsTime_ = 0.0f;		// 記録が出始める時刻(部屋の数で変わる)
	float equipmentTime_ = 0.0f;
	float buttonTime_ = 0.0f;
	float endTime_ = 0.0f;			// すべて出きる時刻

	// ---- レイアウト(1280x720) ----
	static constexpr float kScreenCenterX = 640.0f;
	static constexpr float kTitleY = 50.0f;
	static constexpr float kRouteY = 200.0f;			// 部屋アイコンの中心
	static constexpr float kRouteIconSize = 46.0f;
	static constexpr float kRouteWidth = 1000.0f;		// 部屋アイコンを並べる最大の幅
	static constexpr float kStatsY = 290.0f;
	static constexpr float kStatRowHeight = 46.0f;
	static constexpr float kStatLabelX = 400.0f;
	static constexpr float kStatValueRight = 880.0f;
	static constexpr float kEquipmentY = 500.0f;
	static constexpr float kButtonY = 620.0f;
	static constexpr Vector2 kButtonSize = { 240.0f, 60.0f };

	// ---- 色 ----
	static constexpr Vector4 kTextColor = { 1.0f, 1.0f, 1.0f, 1.0f };
	static constexpr Vector4 kSubTextColor = { 0.72f, 0.72f, 0.8f, 1.0f };
	static constexpr Vector4 kAccentColor = { 0.55f, 0.75f, 1.0f, 1.0f };
	static constexpr Vector4 kGameOverColor = { 1.0f, 0.3f, 0.3f, 1.0f };
	static constexpr Vector4 kClearColor = { 1.0f, 0.82f, 0.25f, 1.0f };
};

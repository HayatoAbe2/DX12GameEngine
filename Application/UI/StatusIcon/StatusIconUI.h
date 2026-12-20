#pragma once
#include "GameCommon.h"
#include <memory>

class BurnStatus;

/// <summary>
/// 状態異常のアイコン(キャラクターの頭上)
/// 溜まっている間: 暗いアイコンの上に、溜まった割合だけ下から明るいアイコンを重ねる
/// 発動した瞬間: 大きく光る。燃えている間: 脈打ちながら、残り時間に合わせて減っていく
/// ※ スプライトは描画のたびに位置を書き換えるので、キャラクターごとに1つ持つ
/// </summary>
class StatusIconUI {
public:
	StatusIconUI();

	// 画像を先に読み込んでおく(シーンの初期化で呼ぶ。プレイ中に初めて読み込むと表示されないことがあるため)
	static void Preload();

	// worldPos: キャラクターの位置、radius: キャラクターの半径(画面上でその分上に出す)
	void Draw(const Vector3& worldPos, float radius, const BurnStatus& burn);

private:
	std::unique_ptr<Sprite> back_;
	std::unique_ptr<Sprite> fill_;

	static constexpr const char* kFireTexture = "Resources/Images/UI/Icons/fire.png";
	// 位置(真上から見下ろすカメラなので、高さではなく画面上でずらす)
	static constexpr float kIconGap = 6.0f;			// キャラクターの上端とアイコンの間(px)
	static constexpr float kIconSize = 36.0f;		// アイコンの大きさ(px)
	static constexpr Vector4 kBackColor = { 0.08f, 0.08f, 0.08f, 0.9f };		// 溜まっていない部分
	static constexpr Vector4 kBuildupColor = { 1.0f, 0.75f, 0.3f, 1.0f };	// 溜まった部分
	static constexpr Vector4 kBurningColor = { 1.0f, 0.4f, 0.1f, 1.0f };	// 燃えている間
	static constexpr float kIgniteFlashTime = 0.3f;		// 発動した瞬間に大きく光る時間(秒)
	static constexpr float kIgniteFlashScale = 0.9f;	// 発動した瞬間の大きさの増加分
	static constexpr float kPulseSpeed = 12.0f;			// 燃えている間の脈打つ速さ
	static constexpr float kPulseScale = 0.1f;			// 燃えている間の脈打つ大きさ
};

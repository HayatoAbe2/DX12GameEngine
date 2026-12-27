#pragma once
#include "GameCommon.h"

class Camera;

// 使わない出口をふさぐバリアのタグ(FloorGenerator が "barrier" から付け替える)。戦闘に関係なく常に出ていて通れない
constexpr const char* kClosedBarrierTag = "closedBarrier";
// チュートリアルの区切りのゲート(段階を終えるまで通れない)と、開けたあとのゲート(通れる。TutorialManager が付け替える)
constexpr const char* kTutorialGateTag = "tutorialGate";
constexpr const char* kTutorialGateOpenTag = "tutorialGateOpen";

// マップタイル
enum class Tile {
	None,
	Floor,
	Wall,
	Goal,
	CombatWall
};

/// <summary>
/// マップ作成
/// </summary>
class MapTile {
public:

	~MapTile();
	void Initialize();
	// シーンデータからマップ更新
	void UpdateMapChange(bool isEditMode);
	void Update(bool canGoal);
	void Draw(Camera* camera);

	const std::vector<std::vector<Tile>>& GetMap() const { return map_; }
	int GetWidth() { return mapWidth_; }
	int GetHeight() { return mapHeight_; }
	float GetTileSize() const { return tileSize_; }

private:
	std::vector<std::vector<Tile>> map_;
	float tileSize_ = 1.5f;
	int mapWidth_ = 64;
	int mapHeight_ = 64;
	
	// パーティクル
	Transform particleTransform_{};
	std::unique_ptr<ParticleSystem> particle_ = nullptr;
	const int particleNum_ = 30;
	float particleRange_ = 3.0f;
	int emitTimer_ = 0;
	const int emitTime_ = 5;
	bool soundPlayed_ = false;

	// ライトのインデックス
	int lightIndex_ = -1;
};


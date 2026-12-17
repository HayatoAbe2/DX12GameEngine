#pragma once
#include <functional>
#include <string>
#include <vector>
#include <memory>
#include "Engine/Asset/Resource/Resource.h"
#include "Engine/Scene/BaseScene/BaseScene.h"
#include <Externals/nlohmann/json.hpp>
#include "Data/DataIssue.h"
#include "Editor/EditHistory.h"

#ifdef USE_IMGUI
#include "imgui_stdlib.h"
#include "../SceneEditor/GizmoCtx.h"
#endif

struct SpawnRate {
    std::string name;
    float weight = 0.0f;
};

/// <summary>
/// 出現率エディタ(ImGui)。Resources/Data/Spawn/Enemy/*.json を編集して保存する
/// (ゲームは敵を抽選するたびにファイルを読むので、保存すると次の抽選から反映される)
/// </summary>
class SpawnRateEditor {
public:
	SpawnRateEditor();
	void Draw(const std::vector<std::string>& enemyNames);

	// 保存した後に呼ばれる
	void SetOnApplied(std::function<void()> onApplied) { onApplied_ = std::move(onApplied); }

private:
    bool Save();
    void Load();

    // 編集
    void AddSpawnRate();
    void RemoveSpawnRate(size_t index);

    nlohmann::ordered_json ToJson() const;
    std::string Snapshot() const;
    std::vector<DataIssue> CollectIssues(const std::vector<std::string>& enemyNames) const;

    std::vector<SpawnRate> spawnRates_;

    // 編集対象ファイル
    std::string filePath_ = "Resources/Data/Spawn/Enemy/Standard.json";

    EditHistory history_;     // 保存済みとの差分(未保存の判定用)
    std::string status_;      // 直前の操作結果
    bool openReloadPopup_ = false;

    std::function<void()> onApplied_;
};

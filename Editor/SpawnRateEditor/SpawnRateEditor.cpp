#include "SpawnRateEditor.h"
#include "Data/JsonFormat.h"
#include "Editor/EditorFile.h"
#include <algorithm>
#include <filesystem>
#include <optional>

#ifdef USE_IMGUI
#include "imgui.h"
#include "Editor/EditorUtil.h"
#endif

SpawnRateEditor::SpawnRateEditor() {
	Load();
	status_.clear();
}

// ----------------------------------------------------------------
// 読み込み・保存
// ----------------------------------------------------------------

nlohmann::ordered_json SpawnRateEditor::ToJson() const {
	nlohmann::ordered_json root = nlohmann::ordered_json::object();
	root["spawnRates"] = nlohmann::ordered_json::array();
	for (const auto& spawnRate : spawnRates_) {
		nlohmann::ordered_json data = nlohmann::ordered_json::object();
		data["name"] = spawnRate.name;
		data["weight"] = spawnRate.weight;
		root["spawnRates"].push_back(data);
	}
	return root;
}

std::string SpawnRateEditor::Snapshot() const {
	return DumpJson(ToJson());
}

bool SpawnRateEditor::Save() {
	if (!EditorFile::WriteJson(filePath_, ToJson())) {
		status_ = "書き込めません: " + filePath_;
		return false;
	}

	history_.Commit(Snapshot());
	history_.MarkSaved();
	status_ = "保存しました。次の抽選から反映されます";
	if (onApplied_) { onApplied_(); }
	return true;
}

void SpawnRateEditor::Load() {
	std::error_code ec;
	if (!std::filesystem::exists(filePath_, ec)) {
		status_ = "ファイルがありません: " + filePath_;
		return;
	}

	nlohmann::ordered_json root;
	if (!EditorFile::ReadJson(filePath_, root) || !root.is_object()) {
		status_ = "読み込めません(JSONが壊れています): " + filePath_;
		return;
	}
	if (!root.contains("spawnRates") || !root["spawnRates"].is_array()) {
		status_ = "読み込めません(spawnRates がありません): " + filePath_;
		return;
	}

	spawnRates_.clear();
	for (const auto& data : root["spawnRates"]) {
		if (!data.is_object()) { continue; }

		// 型が合わない値は無視する(既定値のまま)
		SpawnRate spawnRate;
		if (auto it = data.find("name"); it != data.end() && it->is_string()) {
			spawnRate.name = it->get<std::string>();
		}
		if (auto it = data.find("weight"); it != data.end() && it->is_number()) {
			spawnRate.weight = it->get<float>();
		}
		spawnRates_.push_back(spawnRate);
	}

	history_.Reset(Snapshot());
	status_ = "読み込みました";
}

std::vector<DataIssue> SpawnRateEditor::CollectIssues(const std::vector<std::string>& enemyNames) const {
	std::vector<DataIssue> issues;

	float totalWeight = 0.0f;
	for (const auto& spawnRate : spawnRates_) {
		totalWeight += spawnRate.weight;

		if (spawnRate.name.empty()) {
			issues.push_back({ false, "敵が選ばれていない行があります" });
		} else if (std::find(enemyNames.begin(), enemyNames.end(), spawnRate.name) == enemyNames.end()) {
			issues.push_back({ false, "Enemies.json に存在しない名前です: " + spawnRate.name });
		}
	}
	if (totalWeight <= 0.0f) {
		issues.push_back({ false, "重みの合計が0のため、敵が選ばれません" });
	}
	return issues;
}

// ----------------------------------------------------------------
// 編集
// ----------------------------------------------------------------

void SpawnRateEditor::AddSpawnRate() {
	SpawnRate spawnRate;
	spawnRate.weight = 0.0f;
	spawnRates_.push_back(spawnRate);
}

void SpawnRateEditor::RemoveSpawnRate(size_t index) {
	if (index >= spawnRates_.size()) {
		return;
	}
	spawnRates_.erase(spawnRates_.begin() + index);
}

// ----------------------------------------------------------------
// 画面
// ----------------------------------------------------------------

void SpawnRateEditor::Draw(const std::vector<std::string>& enemyNames) {
#ifdef USE_IMGUI
	EditorUtil::Window window("出現率", ImVec2(420.0f, 520.0f));
	if (!window) { return; }

	const bool dirty = history_.dirty;
	const std::vector<DataIssue> issues = CollectIssues(enemyNames);
	const bool hasError = EditorUtil::HasError(issues);

	// ファイル名設定(再読込で、このファイルを読む)
	ImGui::InputText("ファイル", &filePath_);
	EditorUtil::DirtyMark(dirty);

	if (EditorUtil::SaveButton("保存", hasError)) { Save(); }
	ImGui::SameLine();
	if (EditorUtil::ReloadButton(dirty, openReloadPopup_)) { Load(); }

	EditorUtil::Status(status_);
	EditorUtil::DrawIssues(issues);
	ImGui::Separator();

	float totalWeight = 0.0f;
	for (const auto& r : spawnRates_) { totalWeight += r.weight; }

	std::optional<size_t> removeIndex;
	for (size_t i = 0; i < spawnRates_.size(); ++i) {
		SpawnRate& spawnRate = spawnRates_[i];

		ImGui::PushID(static_cast<int>(i));

		// 敵の名前(登録済みの敵から選ぶ)
		const bool known = std::find(enemyNames.begin(), enemyNames.end(), spawnRate.name) != enemyNames.end();
		const std::string preview = spawnRate.name.empty() ? "(未選択)" : spawnRate.name;
		if (ImGui::BeginCombo("敵", preview.c_str())) {
			for (const auto& name : enemyNames) {
				const bool selected = (name == spawnRate.name);
				if (ImGui::Selectable(name.c_str(), selected)) {
					spawnRate.name = name;
				}
				if (selected) { ImGui::SetItemDefaultFocus(); }
			}
			ImGui::EndCombo();
		}
		if (!spawnRate.name.empty() && !known) {
			ImGui::TextColored(EditorUtil::kErrorColor, "Enemies.json に存在しない名前です");
		}

		// 重み
		EditorUtil::WeightRow("重み(出現率)", spawnRate.weight, totalWeight, "%.2f");

		// 削除(一覧を回っている途中では消さない)
		if (ImGui::Button("削除")) {
			removeIndex = i;
		}

		ImGui::Separator();
		ImGui::PopID();
	}
	if (removeIndex) {
		RemoveSpawnRate(*removeIndex);
	}

	// 追加
	if (ImGui::Button("追加")) {
		AddSpawnRate();
	}

	ImGui::Separator();

	// 合計重み
	ImGui::Text("合計重み : %.2f", totalWeight);

	if (EditorUtil::ReloadConfirmPopup(openReloadPopup_)) { Load(); }

	// 操作が終わったタイミングで、変更を記録する(ドラッグ・入力中は記録しない)
	if (!ImGui::IsAnyItemActive()) {
		history_.Commit(Snapshot());
	}
#endif
}

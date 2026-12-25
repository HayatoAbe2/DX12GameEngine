#include "WeaponEditor.h"
#include "Data/WeaponSerializer.h"
#include "Editor/EditorFile.h"
#include "Editor/NameReferences.h"
#include "Objects/Weapon/Weapon.h"
#include "Objects/Character/Status/Burn/BurnTuning.h"
#include "Objects/Character/Status/Freeze/FreezeTuning.h"
#include "Engine/Contexts/GameContext/GameContext.h"
#include "Engine/Scene/Camera/Camera.h"
#include "Engine/Graphics/GPUResource/RenderTexture/RenderTexture.h"
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <filesystem>
#include <format>
#include <numbers>

#ifdef USE_IMGUI
#include "imgui.h"
#include "imgui_stdlib.h"
#include "Editor/EditorUtil.h"
#endif

namespace {
	constexpr const char* kWeaponDir = "Resources/Data/Weapons";
	constexpr const char* kModelDir = "Resources/Models/Weapons";
	constexpr const char* kEnemySuffix = "_Enemy";

	// モデルのプレビュー
	constexpr uint32_t kPreviewTextureSize = 256;			// レンダーテクスチャの大きさ(px)
	constexpr float kPreviewDisplaySize = 200.0f;			// ImGuiでの表示の大きさ(px)
	const Vector4 kPreviewClearColor = { 0.10f, 0.10f, 0.12f, 1.0f };	// 背景色
	constexpr float kPreviewFovY = 0.45f;					// カメラの縦の画角(ラジアン)
	constexpr float kPreviewMargin = 1.15f;					// モデルの周りの余白(倍率)
	constexpr float kPreviewMinRadius = 0.01f;				// モデルが小さすぎるときの大きさ
	constexpr float kPreviewNearClip = 0.01f;				// カメラの手前の描画範囲
	constexpr float kPreviewRotateSpeed = 1.0f;				// 自動で回すときの速さ(ラジアン/秒)
	constexpr float kPreviewLightDown = 0.6f;				// 光を上から当てる度合い

	// 名前に使える文字(ファイル名とjsonのキーを兼ねるため)
	bool IsValidName(const std::string& name) {
		if (name.empty()) { return false; }
		return std::all_of(name.begin(), name.end(), [](unsigned char c) {
			return std::isalnum(c) || c == '_';
		});
	}
}

WeaponEditor::WeaponEditor() {
	Scan();
}

// プレビュー用のメンバが前方宣言なので、ここで破棄する
WeaponEditor::~WeaponEditor() = default;

std::string WeaponEditor::Snapshot(const WeaponData& weapon) {
	return WeaponSerializer::ToJson(weapon).dump();
}

std::string WeaponEditor::MakeKey(const std::string& name, bool isEnemy) {
	return isEnemy ? name + kEnemySuffix : name;
}

bool WeaponEditor::GetEditingModelOffset(std::string& name, WeaponModelOffset& offset) const {
	if (selected_ < 0 || selected_ >= int(entries_.size())) { return false; }
	name = entries_[selected_].key;
	offset = entries_[selected_].data.modelOffset;
	return true;
}

WeaponEditor::Entry* WeaponEditor::Selected() {
	if (selected_ < 0 || selected_ >= int(entries_.size())) { return nullptr; }
	return &entries_[selected_];
}

void WeaponEditor::Scan() {
	entries_.clear();
	selected_ = -1;
	models_ = EditorFile::ListFiles(kModelDir, { ".obj", ".glb", ".gltf" });

	for (const std::string& fileName : EditorFile::ListFiles(kWeaponDir, { ".json" })) {
		const std::string path = (std::filesystem::path(kWeaponDir) / fileName).generic_string();

		nlohmann::ordered_json root;
		if (!EditorFile::ReadJson(path, root) || !root.is_object()) {
			status_ = "読み込めないファイルがあります: " + path;
			continue;
		}

		for (const auto& [key, value] : root.items()) {
			if (!value.is_object()) { continue; }
			Entry entry;
			entry.key = key;
			entry.path = path;
			entry.data = WeaponSerializer::FromJson(key, nlohmann::json(value));
			entry.history.Reset(Snapshot(entry.data));
			entries_.push_back(std::move(entry));
		}
	}
	SortEntries();
}

void WeaponEditor::SortEntries() {
	const std::string selectedKey = Selected() ? Selected()->key : std::string();

	// プレイヤー用 → 敵用、その中は名前順
	std::stable_sort(entries_.begin(), entries_.end(), [](const Entry& a, const Entry& b) {
		const bool ea = WeaponSerializer::IsEnemyWeapon(a.key);
		const bool eb = WeaponSerializer::IsEnemyWeapon(b.key);
		if (ea != eb) { return !ea; }
		return a.key < b.key;
	});

	selected_ = -1;
	for (int i = 0; i < int(entries_.size()); ++i) {
		if (entries_[i].key == selectedKey) { selected_ = i; }
	}
}

std::string WeaponEditor::CheckNewKey(const std::string& key, bool isEnemy) const {
	const std::string name = isEnemy && WeaponSerializer::IsEnemyWeapon(key)
		? key.substr(0, key.size() - std::string(kEnemySuffix).size()) : key;
	if (name.empty()) { return "名前を入力してください"; }
	if (!IsValidName(name)) { return "名前には英数字と _ だけが使えます"; }
	if (!isEnemy && WeaponSerializer::IsEnemyWeapon(key)) { return "末尾が _Enemy の名前は敵用になります(敵用にチェックしてください)"; }
	for (const auto& e : entries_) {
		if (e.key == key) { return "同じ名前の武器があります"; }
	}
	return {};
}

void WeaponEditor::AddNew(const std::string& key) {
	Entry entry;
	entry.key = key;
	entry.path = (std::filesystem::path(kWeaponDir) / (key + ".json")).generic_string();
	entry.data = WeaponSerializer::FromJson(key, nlohmann::json::object());
	if (!models_.empty()) { entry.data.modelName = models_.front(); }
	entry.history.Reset(Snapshot(entry.data));
	entry.isNew = true;

	entries_.push_back(std::move(entry));
	selected_ = int(entries_.size()) - 1;
	SortEntries();
}

void WeaponEditor::Duplicate() {
	const Entry* source = Selected();
	if (!source) { return; }

	const bool isEnemy = WeaponSerializer::IsEnemyWeapon(source->key);
	const std::string base = isEnemy ? source->key.substr(0, source->key.size() - std::string(kEnemySuffix).size()) : source->key;

	// 空いている名前を探す
	std::string key;
	for (int n = 1; n < 1000; ++n) {
		key = MakeKey(base + "_Copy" + (n > 1 ? std::to_string(n) : ""), isEnemy);
		if (CheckNewKey(key, isEnemy).empty()) { break; }
	}

	Entry entry;
	entry.key = key;
	entry.path = (std::filesystem::path(kWeaponDir) / (key + ".json")).generic_string();
	entry.data = source->data;
	entry.data.name = key;
	entry.history.Reset(Snapshot(entry.data));
	entry.isNew = true;

	entries_.push_back(std::move(entry));
	selected_ = int(entries_.size()) - 1;
	SortEntries();
}

void WeaponEditor::DeleteSelected() {
	Entry* entry = Selected();
	if (!entry) { return; }

	if (!entry->isNew) {
		nlohmann::ordered_json root;
		if (!EditorFile::ReadJson(entry->path, root)) {
			status_ = "削除できませんでした(ファイルを読めません): " + entry->path;
			return;
		}
		root.erase(entry->key);
		if (root.empty()) {
			std::error_code ec;
			std::filesystem::remove(entry->path, ec);
		} else {
			EditorFile::WriteJson(entry->path, root);
		}
		if (onApplied_) { onApplied_(); }
	}

	status_ = "削除しました: " + entry->key;
	entries_.erase(entries_.begin() + selected_);
	selected_ = -1;
}

bool WeaponEditor::Rename(const std::string& newKey, bool updateRefs) {
	Entry* entry = Selected();
	if (!entry) { return false; }

	const std::string oldKey = entry->key;
	const bool isEnemy = WeaponSerializer::IsEnemyWeapon(oldKey);
	const size_t suffixSize = std::string(kEnemySuffix).size();
	const auto baseOf = [&](const std::string& key) { return isEnemy ? key.substr(0, key.size() - suffixSize) : key; };

	// まだファイルに無いなら、メモリ上の名前と保存先を変えるだけ
	if (entry->isNew) {
		entry->key = newKey;
		entry->data.name = newKey;
		entry->path = (std::filesystem::path(kWeaponDir) / (newKey + ".json")).generic_string();
		SortEntries();
		status_ = "名前を変えました: " + oldKey + " → " + newKey;
		return true;
	}

	nlohmann::ordered_json root;
	if (!EditorFile::ReadJson(entry->path, root) || !root.is_object() || !root.contains(oldKey)) {
		status_ = "名前を変えられませんでした(ファイルを読めない、または中身が変わっています): " + entry->path;
		return false;
	}

	// 「武器名.json」に1つだけ入っているファイルは、ファイル名も変える
	const std::filesystem::path oldPath(entry->path);
	const bool moveFile = (oldPath.stem().string() == oldKey) && root.size() == 1;
	const std::string newPath = moveFile
		? (oldPath.parent_path() / (newKey + ".json")).generic_string() : entry->path;
	if (moveFile && std::filesystem::exists(newPath)) {
		status_ = "同じ名前のファイルがあります: " + newPath;
		return false;
	}

	// 先に参照元(敵の武器設定)を書き換える。失敗したら何も変わらない
	const bool rewriteRefs = isEnemy && updateRefs;
	if (rewriteRefs) {
		const NameReferences::Result r = NameReferences::FindOrRenameWeaponUsers(baseOf(oldKey), baseOf(newKey), true);
		if (!r.ok) { status_ = "名前を変えられませんでした: " + r.error; return false; }
	}

	// キーの位置は保ったまま、編集中の内容で差し替える(未保存の変更も一緒に保存される)
	WeaponData data = entry->data;
	data.name = newKey;
	nlohmann::ordered_json rebuilt = nlohmann::ordered_json::object();
	for (const auto& [key, value] : root.items()) {
		if (key == oldKey) { rebuilt[newKey] = WeaponSerializer::ToJson(data); } else { rebuilt[key] = value; }
	}

	if (!EditorFile::WriteJson(newPath, rebuilt)) {
		if (rewriteRefs) { NameReferences::FindOrRenameWeaponUsers(baseOf(newKey), baseOf(oldKey), true); }
		status_ = "名前を変えられませんでした(書き込めません): " + newPath;
		return false;
	}
	if (moveFile) {
		std::error_code ec;
		std::filesystem::remove(oldPath, ec);
	}

	entry->key = newKey;
	entry->path = newPath;
	entry->data = std::move(data);
	entry->history.MarkSaved();
	SortEntries();
	status_ = "名前を変えました: " + oldKey + " → " + newKey;
	if (onApplied_) { onApplied_(); }
	return true;
}

bool WeaponEditor::Save(Entry& entry) {
	// 他の武器が同じファイルにあっても残すため、いったん読み込んでから差し替える
	nlohmann::ordered_json root;
	if (!EditorFile::ReadJson(entry.path, root)) {
		status_ = "保存できませんでした(既存のファイルを読めません): " + entry.path;
		return false;
	}
	if (!root.is_object()) { root = nlohmann::ordered_json::object(); }

	root[entry.key] = WeaponSerializer::ToJson(entry.data);
	if (!EditorFile::WriteJson(entry.path, root)) {
		status_ = "保存できませんでした(書き込めません): " + entry.path;
		return false;
	}

	entry.isNew = false;
	entry.history.MarkSaved();
	status_ = "保存しました: " + entry.path;
	if (onApplied_) { onApplied_(); }
	return true;
}

void WeaponEditor::ApplySnapshot(Entry& entry, const std::string& snapshot) {
	try {
		entry.data = WeaponSerializer::FromJson(entry.key, nlohmann::json::parse(snapshot));
	} catch (...) {}
}

void WeaponEditor::Undo(Entry& entry) {
	if (auto snapshot = entry.history.Undo()) { ApplySnapshot(entry, *snapshot); }
}

void WeaponEditor::Redo(Entry& entry) {
	if (auto snapshot = entry.history.Redo()) { ApplySnapshot(entry, *snapshot); }
}

// ----------------------------------------------------------------
// 画面
// ----------------------------------------------------------------

void WeaponEditor::Draw() {
#ifdef USE_IMGUI
	EditorUtil::Window window("武器エディタ", ImVec2(920.0f, 680.0f));
	if (!window) { return; }

	ImGui::BeginChild("list", ImVec2(230.0f, 0.0f), ImGuiChildFlags_Borders);
	DrawList();
	ImGui::EndChild();

	ImGui::SameLine();

	ImGui::BeginChild("editor", ImVec2(0.0f, 0.0f));
	if (Entry* entry = Selected()) {
		DrawEditor(*entry);
	} else {
		ImGui::TextDisabled("左の一覧から武器を選んでください");
	}
	ImGui::EndChild();

	DrawPopups();
#endif
}

void WeaponEditor::DrawList() {
#ifdef USE_IMGUI
	if (ImGui::Button("新規")) { openNewPopup_ = true; }
	ImGui::SameLine();
	ImGui::BeginDisabled(Selected() == nullptr);
	if (ImGui::Button("複製")) { Duplicate(); }
	ImGui::SameLine();
	if (ImGui::Button("名前変更")) { openRenamePopup_ = true; }
	ImGui::SameLine();
	if (ImGui::Button("削除")) { openDeletePopup_ = true; }
	ImGui::EndDisabled();

	const bool anyDirty = std::any_of(entries_.begin(), entries_.end(), [](const Entry& e) { return e.history.dirty || e.isNew; });
	if (EditorUtil::ReloadButton(anyDirty, openReloadPopup_)) { Scan(); }
	ImGui::Separator();

	for (int group = 0; group < 2; ++group) {
		ImGui::SeparatorText(group == 0 ? "プレイヤー用" : "敵用");
		for (int i = 0; i < int(entries_.size()); ++i) {
			const Entry& e = entries_[i];
			if (WeaponSerializer::IsEnemyWeapon(e.key) != (group == 1)) { continue; }

			const std::string label = EditorUtil::DirtyLabel(e.key, e.history.dirty || e.isNew);
			if (ImGui::Selectable(label.c_str(), selected_ == i)) { selected_ = i; }
		}
	}
#endif
}

void WeaponEditor::DrawPopups() {
#ifdef USE_IMGUI
	if (openNewPopup_) { ImGui::OpenPopup("新規武器"); openNewPopup_ = false; newName_.clear(); newIsEnemy_ = false; }
	if (openDeletePopup_) { ImGui::OpenPopup("武器を削除"); openDeletePopup_ = false; }
	if (openRenamePopup_) {
		ImGui::OpenPopup("武器の名前変更");
		openRenamePopup_ = false;
		renameUpdateRefs_ = true;
		renameName_.clear();
		if (const Entry* e = Selected()) {
			renameName_ = WeaponSerializer::IsEnemyWeapon(e->key)
				? e->key.substr(0, e->key.size() - std::string(kEnemySuffix).size()) : e->key;
		}
	}

	if (ImGui::BeginPopupModal("新規武器", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
		ImGui::InputText("名前", &newName_);
		ImGui::Checkbox("敵用(名前の末尾に _Enemy を付けます)", &newIsEnemy_);

		const std::string key = MakeKey(newName_, newIsEnemy_);
		const std::string problem = CheckNewKey(key, newIsEnemy_);
		if (problem.empty()) {
			ImGui::TextDisabled("保存先: %s/%s.json", kWeaponDir, key.c_str());
		} else {
			ImGui::TextColored(EditorUtil::kErrorColor, "%s", problem.c_str());
		}

		ImGui::BeginDisabled(!problem.empty());
		if (ImGui::Button("作成")) {
			AddNew(key);
			ImGui::CloseCurrentPopup();
		}
		ImGui::EndDisabled();
		ImGui::SameLine();
		if (ImGui::Button("キャンセル")) { ImGui::CloseCurrentPopup(); }
		ImGui::EndPopup();
	}

	if (ImGui::BeginPopupModal("武器の名前変更", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
		if (const Entry* e = Selected()) {
			const bool isEnemy = WeaponSerializer::IsEnemyWeapon(e->key);
			const std::string newKey = MakeKey(renameName_, isEnemy);
			std::string problem = (newKey == e->key) ? "今と同じ名前です" : CheckNewKey(newKey, isEnemy);

			ImGui::Text("「%s」の新しい名前", e->key.c_str());
			ImGui::InputText("名前", &renameName_);
			if (isEnemy) { ImGui::TextDisabled("敵用なので、末尾に _Enemy が付きます: %s", newKey.c_str()); }

			if (!problem.empty()) {
				ImGui::TextColored(EditorUtil::kErrorColor, "%s", problem.c_str());
			}

			// この武器を使っている敵
			if (isEnemy) {
				const std::string base = e->key.substr(0, e->key.size() - std::string(kEnemySuffix).size());
				const NameReferences::Result users = NameReferences::FindOrRenameWeaponUsers(base, std::string(), false);
				if (!users.locations.empty()) {
					ImGui::Checkbox("敵の武器設定(Enemies.json)も新しい名前に書き換える", &renameUpdateRefs_);
					for (const std::string& location : users.locations) { ImGui::BulletText("%s", location.c_str()); }
					if (!renameUpdateRefs_) {
						ImGui::TextColored(EditorUtil::kWarnColor, "書き換えないと、これらの敵は武器が見つからなくなります");
					}
				}
			} else {
				ImGui::TextColored(EditorUtil::kWarnColor,
					"コード側(WeaponManager.h の武器名の一覧など)が名前で呼んでいる武器は、\n名前を変えると見つからなくなります。");
			}
			if (!e->isNew) {
				ImGui::TextDisabled("編集中の内容も一緒に保存され、ゲームのデータが再読み込みされます。");
			}

			ImGui::BeginDisabled(!problem.empty());
			if (ImGui::Button("変更する")) {
				Rename(newKey, renameUpdateRefs_);
				ImGui::CloseCurrentPopup();
			}
			ImGui::EndDisabled();
			ImGui::SameLine();
		}
		if (ImGui::Button("キャンセル")) { ImGui::CloseCurrentPopup(); }
		ImGui::EndPopup();
	}

	if (ImGui::BeginPopupModal("武器を削除", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
		if (const Entry* e = Selected()) {
			ImGui::Text("「%s」を削除します。", e->key.c_str());
			if (!e->isNew) { ImGui::TextDisabled("ファイル(%s)から取り除かれます。", e->path.c_str()); }
		}
		if (ImGui::Button("削除する")) {
			DeleteSelected();
			ImGui::CloseCurrentPopup();
		}
		ImGui::SameLine();
		if (ImGui::Button("キャンセル")) { ImGui::CloseCurrentPopup(); }
		ImGui::EndPopup();
	}

	if (EditorUtil::ReloadConfirmPopup(openReloadPopup_)) { Scan(); }
#endif
}

void WeaponEditor::DrawEditor(Entry& entry) {
#ifdef USE_IMGUI
	WeaponData& w = entry.data;
	const bool isEnemy = WeaponSerializer::IsEnemyWeapon(entry.key);

	// Ctrl+Z / Ctrl+Y(文字入力中は除く)
	if (ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) && !ImGui::IsAnyItemActive()) {
		const ImGuiIO& io = ImGui::GetIO();
		if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_Z, false)) {
			if (io.KeyShift) { Redo(entry); } else { Undo(entry); }
		} else if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_Y, false)) {
			Redo(entry);
		}
	}

	// ---- ヘッダ ----
	ImGui::Text("%s", entry.key.c_str());
	ImGui::SameLine();
	ImGui::TextDisabled("%s%s", entry.path.c_str(), entry.isNew ? "(未保存の新規)" : "");

	const std::vector<DataIssue> issues = WeaponSerializer::Validate(w);
	const bool hasError = EditorUtil::HasError(issues);

	if (EditorUtil::SaveButton("保存して反映", hasError)) { Save(entry); }

	ImGui::SameLine();
	ImGui::BeginDisabled(entry.history.undo.empty());
	if (ImGui::Button("元に戻す")) { Undo(entry); }
	ImGui::EndDisabled();
	ImGui::SameLine();
	ImGui::BeginDisabled(entry.history.redo.empty());
	if (ImGui::Button("やり直す")) { Redo(entry); }
	ImGui::EndDisabled();
	EditorUtil::DirtyMark(entry.history.dirty || entry.isNew);

	// ---- テスト用:この武器をプレイヤーの足元に出す ----
	if (onSpawn_) {
		const bool needSave = entry.history.dirty || entry.isNew;
		ImGui::BeginDisabled(hasError || isEnemy);
		if (ImGui::Button(needSave ? "保存してプレイヤーの足元に出す" : "プレイヤーの足元に出す")) {
			// 保存すると武器データが再読み込みされ、編集した内容で出る
			if (!needSave || Save(entry)) { onSpawn_(entry.key); }
		}
		ImGui::EndDisabled();
		if (isEnemy && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
			ImGui::SetTooltip("敵用の武器は拾えません。敵エディタで、この武器を持つ敵を出してください");
		}
	}

	EditorUtil::Status(status_);
	EditorUtil::DrawIssues(issues);
	ImGui::Separator();

	// ---- 基本 ----
	if (ImGui::CollapsingHeader("基本", ImGuiTreeNodeFlags_DefaultOpen)) {
		// モデル
		const char* preview = w.modelName.empty() ? "(未選択)" : w.modelName.c_str();
		if (ImGui::BeginCombo("モデル", preview)) {
			for (const std::string& model : models_) {
				const bool selected = (model == w.modelName);
				if (ImGui::Selectable(model.c_str(), selected)) { w.modelName = model; }
				if (selected) { ImGui::SetItemDefaultFocus(); }
			}
			ImGui::EndCombo();
		}
		if (!w.modelName.empty() && std::find(models_.begin(), models_.end(), w.modelName) == models_.end()) {
			ImGui::TextColored(EditorUtil::kErrorColor, "%s にモデルが見つかりません", kModelDir);
		}

		// モデルの補正
		if (ImGui::TreeNodeEx("モデルの補正", w.modelOffset.IsDefault() ? 0 : ImGuiTreeNodeFlags_DefaultOpen)) {
			DrawModelOffset(w.modelOffset);
			ImGui::TreePop();
		}

		// モデルのプレビュー
		if (ImGui::TreeNodeEx("モデルのプレビュー", ImGuiTreeNodeFlags_DefaultOpen)) {
			DrawModelPreview(w);
			ImGui::TreePop();
		}

		// レア度
		static const char* kRarityNames[] = { "Common", "Rare", "Epic", "Legendary" };
		int rarity = std::clamp(int(w.rarity) - 1, 0, 3);
		if (ImGui::Combo("レア度", &rarity, kRarityNames, 4)) { w.rarity = Rarity(rarity + 1); }

		// 説明文(拾う前の概要に表示)
		if (!isEnemy) {
			ImGui::InputText("表示名", &w.displayName);
			ImGui::InputTextMultiline("説明", &w.description, ImVec2(0.0f, ImGui::GetTextLineHeight() * 3.5f));
		}

		EditorUtil::DragFloat("重さ(射撃中の減速)", &w.stats.weight, 0.01f, 0.0f, 1.0f);
		EditorUtil::DragFloat("クールタイム(秒)", &w.stats.shootCoolTime, 0.01f, 0.0f, 30.0f);
		// ブレ(設置攻撃は置く位置、それ以外は撃つ向きがずれる)
		if (w.traits.areaAttack) {
			EditorUtil::DragFloat("ブレ(置く位置のX・Zのずれ ±)", &w.stats.spread, 0.05f, 0.0f, 20.0f);
		} else {
			EditorUtil::DragFloat("ブレ(撃つ向きの左右のずれ ±度)", &w.stats.spread, 0.1f, 0.0f, 90.0f, "%.1f");
		}
		if (!isEnemy) {
			EditorUtil::DragFloat("最大チャージ(弾数)", &w.stats.maxCharge, 0.1f, 0.0f, 100.0f, "%.1f");
			EditorUtil::DragFloat("1発分のチャージ時間(秒)", &w.stats.chargeTime, 0.01f, 0.0f, 30.0f);
		}
	}

	// ---- 弾 ----
	if (ImGui::CollapsingHeader("弾", ImGuiTreeNodeFlags_DefaultOpen)) {
		auto& b = w.bullet;
		EditorUtil::DragFloat("ダメージ", &b.damage, 0.1f, -1000.0f, 10000.0f, "%.1f");
		EditorUtil::DragFloat("大きさ(半径)", &b.radius, 0.01f, 0.0f, 20.0f);
		EditorUtil::DragFloat("弾速", &b.speed, 0.1f, 0.0f, 500.0f, "%.1f");
		EditorUtil::DragInt("寿命(フレーム)", &b.lifeTime, 1.0f, 0, 100000);
		ImGui::SameLine();
		ImGui::TextDisabled("= %.2f秒", float(b.lifeTime) / 60.0f);
		EditorUtil::DragFloat("ノックバック", &b.knockback, 0.01f, 0.0f, 20.0f);

		float color[4] = { b.color.x, b.color.y, b.color.z, b.color.w };
		if (ImGui::ColorEdit4("色", color)) {
			b.color = { color[0], color[1], color[2], color[3] };
		}
	}

	// ---- 武器の特性 ----
	if (ImGui::CollapsingHeader("武器の特性", ImGuiTreeNodeFlags_DefaultOpen)) {
		MultiShotParam multiDefault{};
		multiDefault.count = 3;
		multiDefault.maxAngle = 30.0f;
		multiDefault.random = false;
		EditorUtil::Section("同時発射(multiShot)", w.traits.multiShot, multiDefault, [](MultiShotParam& m) {
			int count = m.count;
			if (EditorUtil::DragInt("発射数", &count, 0.1f, 1, 60)) { m.count = static_cast<int8_t>(count); }
			EditorUtil::DragFloat("拡散角度(度)", &m.maxAngle, 0.5f, 0.0f, 360.0f, "%.1f");
			ImGui::Checkbox("角度範囲内でランダム", &m.random);
		});

		ChargeParam chargeDefault{};
		chargeDefault.time = 1.0f;
		chargeDefault.damage = 5.0f;
		EditorUtil::Section("溜め射撃(charge)", w.traits.charge, chargeDefault, [](ChargeParam& c) {
			EditorUtil::DragFloat("最大までの時間(秒)", &c.time, 0.01f, 0.0f, 30.0f);
			EditorUtil::DragFloat("最大時の追加ダメージ", &c.damage, 0.1f, 0.0f, 10000.0f, "%.1f");
		});

		BurstParam burstDefault{};
		burstDefault.count = 3;
		burstDefault.interval = 0.1f;
		EditorUtil::Section("バースト(burst)", w.traits.burst, burstDefault, [](BurstParam& bu) {
			EditorUtil::DragInt("連続回数", &bu.count, 0.1f, 1, 60);
			EditorUtil::DragFloat("間隔(秒)", &bu.interval, 0.005f, 0.0f, 5.0f, "%.3f");
		});

		RampUpParam rampUpDefault{};
		rampUpDefault.stepRate = 0.9f;
		rampUpDefault.minRate = 0.25f;
		rampUpDefault.resetTime = 0.4f;
		EditorUtil::Section("連射加速(rampUp)", w.traits.rampUp, rampUpDefault, [&w](RampUpParam& r) {
			ImGui::TextDisabled("撃ち続けるほど射撃間隔が短くなります");
			EditorUtil::DragFloat("1発ごとに間隔に掛ける倍率", &r.stepRate, 0.005f, 0.01f, 1.0f, "%.3f");
			EditorUtil::DragFloat("最短の倍率", &r.minRate, 0.005f, 0.01f, 1.0f, "%.3f");
			EditorUtil::DragFloat("戻るまでの時間(秒)", &r.resetTime, 0.01f, 0.0f, 10.0f);
			// 目安: 最短になるまでの発数と、最短の間隔
			if (r.stepRate > 0.0f && r.stepRate < 1.0f && r.minRate > 0.0f && r.minRate < 1.0f) {
				const int shots = int(std::ceil(std::log(r.minRate) / std::log(r.stepRate)));
				ImGui::Text("最短まで %d発 / 最短の間隔 %.3f秒", shots, w.stats.shootCoolTime * r.minRate);
			}
		});

		AreaAttackParam areaDefault{};
		areaDefault.radius = 2.0f;
		areaDefault.delay = 0.8f;
		areaDefault.duration = 0.0f;
		areaDefault.hitInterval = 0.5f;
		areaDefault.offset = 3.0f;
		EditorUtil::Section("範囲攻撃の設置(areaAttack)", w.traits.areaAttack, areaDefault, [](AreaAttackParam& a) {
			ImGui::TextDisabled("弾の代わりに範囲攻撃を置きます");
			EditorUtil::DragFloat("半径", &a.radius, 0.05f, 0.0f, 30.0f);
			EditorUtil::DragFloat("判定が出るまで(秒)", &a.delay, 0.01f, 0.0f, 10.0f);
			EditorUtil::DragFloat("判定が残る時間(秒)", &a.duration, 0.01f, 0.0f, 30.0f);
			EditorUtil::DragFloat("同じ相手に当たる間隔(秒)", &a.hitInterval, 0.01f, 0.0f, 10.0f);
			EditorUtil::DragFloat("ターゲットなしの距離(前方)", &a.offset, 0.05f, 0.0f, 30.0f);

			// 見た目
			AreaLobParam lobDefault{};
			lobDefault.height = 3.0f;
			EditorUtil::Section("弓なりに飛ぶ弾(lob)", a.lob, lobDefault, [](AreaLobParam& l) {
				ImGui::TextDisabled("判定が出るまでの時間で、銃口から着弾点まで飛びます(見た目だけ)");
				EditorUtil::DragFloat("いちばん高いところ", &l.height, 0.05f, 0.0f, 30.0f);
			});
		});
	}

	// ---- 弾の性質 ----
	if (ImGui::CollapsingHeader("弾の性質", ImGuiTreeNodeFlags_DefaultOpen)) {
		auto& t = w.bullet.traits;

		ImGui::SeparatorText("移動");
		Orbit orbitDefault{};
		orbitDefault.radius = 3.0f;
		orbitDefault.speed = 2.0f;
		EditorUtil::Section("軌道(orbit)", t.move.orbit, orbitDefault, [](Orbit& o) {
			EditorUtil::DragFloat("半径", &o.radius, 0.05f, 0.0f, 50.0f);
			EditorUtil::DragFloat("回転速度", &o.speed, 0.05f, -50.0f, 50.0f);
		});
		Wave waveDefault{};
		waveDefault.amplitude = 1.0f;
		waveDefault.speed = 1.0f;
		waveDefault.maxAngle = 30.0f;
		EditorUtil::Section("蛇行(wave)", t.move.wave, waveDefault, [](Wave& v) {
			EditorUtil::DragFloat("振幅", &v.amplitude, 0.05f, 0.0f, 50.0f);
			EditorUtil::DragFloat("速さ", &v.speed, 0.05f, 0.0f, 50.0f);
			EditorUtil::DragFloat("最大角度(度)", &v.maxAngle, 0.5f, 0.0f, 180.0f, "%.1f");
		});
		Accel accelDefault{};
		accelDefault.rate = 1.02f;
		EditorUtil::Section("加速(accel)", t.move.accel, accelDefault, [](Accel& a) {
			EditorUtil::DragFloat("加速率(毎フレーム掛ける)", &a.rate, 0.001f, 0.0f, 2.0f, "%.3f");
		});
		Boomerang boomerangDefault{};
		boomerangDefault.distance = 8.0f;
		boomerangDefault.returnSpeed = w.bullet.speed;
		EditorUtil::Section("ブーメラン(boomerang)", t.move.boomerang, boomerangDefault, [](Boomerang& b) {
			ImGui::TextDisabled("遅くなりながら飛び、止まったら撃った人へ戻ります。敵は突き抜けます");
			EditorUtil::DragFloat("飛ぶ距離", &b.distance, 0.05f, 0.0f, 50.0f);
			EditorUtil::DragFloat("戻る速さ(最高)", &b.returnSpeed, 0.1f, 0.0f, 200.0f, "%.1f");
		});

		ImGui::SeparatorText("何かに当たったとき");
		Explode explodeDefault{};
		explodeDefault.radius = 3.0f;
		explodeDefault.damage = w.bullet.damage;
		EditorUtil::Section("爆発(explode)", t.onHitAnything.explode, explodeDefault, [](Explode& e) {
			EditorUtil::DragFloat("半径", &e.radius, 0.05f, 0.0f, 50.0f);
			EditorUtil::DragFloat("ダメージ", &e.damage, 0.1f, 0.0f, 10000.0f, "%.1f");
		});

		ImGui::SeparatorText("壁に当たったとき");
		Ricochet ricochetDefault{};
		ricochetDefault.count = 2;
		ricochetDefault.onHitEnemy = false;
		ricochetDefault.toEnemy = false;
		EditorUtil::Section("跳弾(ricochet)", t.onHitWall.ricochet, ricochetDefault, [](Ricochet& r) {
			EditorUtil::DragInt("回数", &r.count, 0.1f, 0, 100);
		});

		ImGui::SeparatorText("敵に当たったとき");
		Piercing piercingDefault{};
		piercingDefault.count = 1;
		EditorUtil::Section("貫通(piercing)", t.onHitEnemy.piercing, piercingDefault, [](Piercing& p) {
			EditorUtil::DragInt("貫通回数", &p.count, 0.1f, 0, 100);
			EditorUtil::DragFloat("同じ敵へのヒット間隔(秒)", &p.hitInterval, 0.01f, 0.0f, 10.0f);
			ImGui::TextDisabled("別の敵にはすぐ当たります。0なら、重なっている間毎フレーム当たります");
		});
		Slow slowDefault{};
		slowDefault.rate = 50.0f;
		slowDefault.time = 2.0f;
		EditorUtil::Section("減速(slow)", t.onHitEnemy.slow, slowDefault, [](Slow& s) {
			ImGui::TextDisabled("減速の割合と時間は、ゲーム側で固定値(5秒・0.4倍)です");
			EditorUtil::DragFloat("割合(%)(未反映)", &s.rate, 0.5f, 0.0f, 100.0f, "%.1f");
			EditorUtil::DragFloat("時間(秒)(未反映)", &s.time, 0.05f, 0.0f, 60.0f);
		});
		Burn burnDefault{};
		burnDefault.stack = 20.0f;
		EditorUtil::Section("炎上(burn)", t.onHitEnemy.burn, burnDefault, [](Burn& b) {
			EditorUtil::DragFloat("蓄積量(1回)", &b.stack, 0.5f, 0.0f, 10000.0f, "%.1f");
			ImGui::TextDisabled("当たるたびに敵の炎上ゲージに溜まり、満タンで燃えます(爆発・範囲攻撃にも乗ります)");
			// 何回当てると発動するか(発動に必要な量は Tuning の Status/Burn にある)
			if (b.stack > 0.0f) {
				const BurnTuning& tuning = BurnTuning::Get();
				auto hits = [&](float threshold) { return int(std::ceil(threshold / b.stack)); };
				ImGui::Text("発動まで: 通常 %d 回 / 強敵 %d 回 / ボス %d 回",
					hits(tuning.stack.thresholdNormal), hits(tuning.stack.thresholdElite), hits(tuning.stack.thresholdBoss));
				ImGui::Text("発動時: %.1f ダメージ × %d 回(%.1f 秒ごと)", tuning.damage,
					(std::max)(int(std::round(tuning.stack.duration / (std::max)(tuning.interval, 0.05f))), 1), tuning.interval);
			}
		});
		Freeze freezeDefault{};
		freezeDefault.stack = 1.0f;
		EditorUtil::Section("凍結(freeze)", t.onHitEnemy.freeze, freezeDefault, [](Freeze& f) {
			EditorUtil::DragFloat("スタック数(1回)", &f.stack, 0.05f, 0.0f, 1000.0f, "%.2f");
			ImGui::TextDisabled("溜まるほど敵の移動が遅くなり、必要な数に届くと凍ります(爆発・範囲攻撃にも乗ります)");
			// 何回当てると凍るか(必要な数は Tuning の Status/Freeze にある)
			if (f.stack > 0.0f) {
				const FreezeTuning& tuning = FreezeTuning::Get();
				auto hits = [&](float threshold) { return int(std::ceil(threshold / f.stack)); };
				ImGui::Text("凍るまで: 通常 %d 回 / 強敵 %d 回 / ボス %d 回",
					hits(tuning.stack.thresholdNormal), hits(tuning.stack.thresholdElite), hits(tuning.stack.thresholdBoss));
				ImGui::Text("凍る時間: %.1f 秒 / 凍る直前の速さ: %.0f%%", tuning.stack.duration, tuning.minSpeedRate * 100.0f);
			}
		});
	}

	// ---- 目安 ----
	if (ImGui::CollapsingHeader("目安とプレビュー", ImGuiTreeNodeFlags_DefaultOpen)) {
		DrawPreview(w);
	}

	// 操作が終わったタイミングで履歴に積む(ドラッグ・入力中は積まない)
	if (!ImGui::IsAnyItemActive()) {
		entry.history.Commit(Snapshot(w));
	}
#endif
}

void WeaponEditor::DrawModelOffset(WeaponModelOffset& o) {
#ifdef USE_IMGUI
	ImGui::PushID("modelOffset");
	ImGui::PushTextWrapPos(0.0f);
	ImGui::TextDisabled("前が +Z、持ち手が原点付近になるように合わせます。プレイヤーが同じ武器を持っていれば、保存しなくてもすぐ見た目に反映されます");
	ImGui::PopTextWrapPos();

	EditorUtil::DragFloat("大きさ(倍)", &o.scale, 0.01f, 0.001f, 100.0f, "%.3f");

	// 回転(度)。90度ずつ回すボタン付き
	ImGui::DragFloat3("回転(度) X/Y/Z", &o.rotate.x, 0.5f, -360.0f, 360.0f, "%.1f");
	auto turn = [](float& angle, float add) {
		angle = std::fmod(angle + add, 360.0f);
		if (angle > 180.0f) { angle -= 360.0f; }
		if (angle <= -180.0f) { angle += 360.0f; }
		};
	if (ImGui::SmallButton("X +90")) { turn(o.rotate.x, 90.0f); }
	ImGui::SameLine();
	if (ImGui::SmallButton("Y +90")) { turn(o.rotate.y, 90.0f); }
	ImGui::SameLine();
	if (ImGui::SmallButton("Z +90")) { turn(o.rotate.z, 90.0f); }
	ImGui::SameLine();
	if (ImGui::SmallButton("Y 180(前後反転)")) { turn(o.rotate.y, 180.0f); }

	ImGui::DragFloat3("位置のずれ X/Y/Z", &o.translate.x, 0.01f, -10.0f, 10.0f, "%.2f");

	// 銃口
	ImGui::Checkbox("銃口を手で指定する", &o.useMuzzle);
	if (o.useMuzzle) {
		ImGui::DragFloat3("銃口 X/Y/Z", &o.muzzle.x, 0.01f, -10.0f, 10.0f, "%.2f");
		ImGui::TextDisabled("補正後の武器の座標です(前が +Z)");
	} else {
		ImGui::TextDisabled("銃口: 補正後のモデルの +Z のいちばん先(自動)");
	}

	if (ImGui::Button("補正をリセット")) { o = WeaponModelOffset{}; }
	ImGui::PopID();
#endif
}

void WeaponEditor::DrawPreview(const WeaponData& w) {
#ifdef USE_IMGUI
	// 範囲攻撃を置く武器は弾を撃たないので、置く範囲だけを出す
	if (w.traits.areaAttack) {
		const AreaAttackParam& a = *w.traits.areaAttack;
		ImGui::Text("範囲攻撃: 半径 %.1f / ダメージ %.1f", a.radius, w.bullet.damage);
		ImGui::Text("ターゲットの位置に置く(いなければ前方 %.1f)", a.offset);
		if (a.duration > 0.0f) {
			ImGui::Text("判定: %.2f秒後から %.2f秒残る(%.2f秒ごとに当たる)", a.delay, a.duration, a.hitInterval);
		} else {
			ImGui::Text("判定: %.2f秒後に一瞬", a.delay);
		}
		if (a.lob) {
			ImGui::Text("見た目: 弓なりに飛ぶ弾(高さ %.1f、%.2f秒で着弾)", a.lob->height, a.delay);
		}
		return;
	}

	const float range = WeaponSerializer::EstimateRange(w);
	if (range >= WeaponSerializer::kMaxRange) {
		ImGui::Text("射程: 壁に当たるまで");
	} else {
		ImGui::Text("射程: %.1f", range);
	}

	// 1回の射撃で出る弾数とダメージ
	const int multi = w.traits.multiShot ? (std::max)(1, int(w.traits.multiShot->count)) : 1;
	const int burst = w.traits.burst ? (std::max)(1, w.traits.burst->count) : 1;
	const float damagePerTrigger = w.bullet.damage * float(multi * burst);
	ImGui::Text("1回の射撃: %d発 / ダメージ合計 %.1f", multi * burst, damagePerTrigger);
	if (w.stats.shootCoolTime > 0.0f) {
		ImGui::Text("毎秒ダメージ(目安・全弾命中): %.1f", damagePerTrigger / w.stats.shootCoolTime);
	}
	if (w.traits.burst) {
		ImGui::Text("バーストの所要時間: %.2f秒", float((std::max)(w.traits.burst->count - 1, 0)) * w.traits.burst->interval);
	}
	if (!WeaponSerializer::IsEnemyWeapon(w.name)) {
		ImGui::Text("連射: 満タン %.1f発 / 1発回復 %.2f秒", w.stats.maxCharge, w.stats.chargeTime);
	}

	// 真上から見た射撃の広がり(上が前方)
	const ImVec2 size(260.0f, 170.0f);
	const ImVec2 p0 = ImGui::GetCursorScreenPos();
	ImGui::Dummy(size);
	ImDrawList* draw = ImGui::GetWindowDrawList();
	draw->AddRectFilled(p0, ImVec2(p0.x + size.x, p0.y + size.y), IM_COL32(24, 24, 28, 255));
	draw->AddRect(p0, ImVec2(p0.x + size.x, p0.y + size.y), IM_COL32(90, 90, 100, 255));

	const ImVec2 origin(p0.x + size.x * 0.5f, p0.y + size.y - 12.0f);
	const float drawRange = (std::min)(range, 60.0f);
	const float scale = (drawRange > 0.001f) ? (size.y - 30.0f) / drawRange : 1.0f;
	const ImU32 color = ImGui::ColorConvertFloat4ToU32(ImVec4(w.bullet.color.x, w.bullet.color.y, w.bullet.color.z, 1.0f));

	if (w.bullet.traits.move.orbit) {
		// 軌道弾は自分を中心に回る
		draw->AddCircle(ImVec2(origin.x, origin.y - 40.0f), w.bullet.traits.move.orbit->radius * scale, color, 48);
	} else {
		const int lines = (w.traits.multiShot && !w.traits.multiShot->random) ? (std::max)(1, int(w.traits.multiShot->count)) : 1;
		const float maxAngle = (w.traits.multiShot ? w.traits.multiShot->maxAngle : 0.0f) * std::numbers::pi_v<float> / 180.0f;
		for (int i = 0; i < lines; ++i) {
			const float angle = (lines > 1) ? -maxAngle * 0.5f + maxAngle * float(i) / float(lines - 1) : 0.0f;
			const ImVec2 end(origin.x + std::sin(angle) * drawRange * scale, origin.y - std::cos(angle) * drawRange * scale);
			draw->AddLine(origin, end, color, 1.5f);
			draw->AddCircle(end, (std::max)(2.0f, w.bullet.radius * scale), color);
		}
	}
	draw->AddCircleFilled(origin, 3.0f, IM_COL32(255, 255, 255, 255));
	if (range > 60.0f) {
		ImGui::TextDisabled("(射程が長いため、図は60までを表示しています)");
	}
#endif
}

void WeaponEditor::DrawModelPreview(const WeaponData& w) {
#ifdef USE_IMGUI
	if (w.modelName.empty() || std::find(models_.begin(), models_.end(), w.modelName) == models_.end()) {
		ImGui::TextDisabled("(モデルがありません)");
		return;
	}

	auto& ctx = GameContext::GetInstance();
	auto& render = ctx.Render();

	// 描画先とカメラ(初めて開いたときに作る)
	if (!previewTexture_) {
		previewTexture_ = render.CreateRenderTexture(kPreviewTextureSize, kPreviewTextureSize, kPreviewClearColor);
		previewCamera_ = std::make_unique<Camera>();
	}

	// モデル(変わったときだけ読み込む)
	const bool modelChanged = !previewModel_ || previewModelName_ != w.modelName;
	if (modelChanged) {
		previewModel_ = ctx.Asset().LoadModel(kModelDir, w.modelName);
		previewModelName_ = w.modelName;
	}
	if (!previewModel_) { return; }

	// 補正(変わったときだけ)。カメラを合わせるため、補正後のモデルの中心と大きさも求める
	if (modelChanged || !(previewOffset_ == w.modelOffset)) {
		previewOffset_ = w.modelOffset;
		const Matrix4x4 rootMatrix = Weapon::ApplyModelOffsetToModel(previewModel_.get(), previewOffset_);
		Vector3 minPos{};
		Vector3 maxPos{};
		if (Weapon::GetModelBounds(previewModel_.get(), rootMatrix, minPos, maxPos)) {
			previewCenter_ = (minPos + maxPos) * 0.5f;
			previewRadius_ = (std::max)(Length(maxPos - minPos) * 0.5f, kPreviewMinRadius);
		} else {
			previewCenter_ = {};
			previewRadius_ = 1.0f;
		}
	}

	// 操作
	ImGui::Checkbox("回転させる", &previewRotate_);
	ImGui::SameLine();
	if (ImGui::SmallButton("横向きに戻す")) {
		previewYaw_ = 0.0f;
		previewRotate_ = false;
	}
	if (previewRotate_) {
		previewYaw_ = std::fmod(previewYaw_ + kPreviewRotateSpeed * ctx.GetDeltatime(), 2.0f * std::numbers::pi_v<float>);
	}

	// カメラ: +X側から横向きに見る(武器の前 +Z が右)。モデル全体が収まる距離に置く
	const float yaw = -std::numbers::pi_v<float> *0.5f + previewYaw_;
	const Vector3 forward = { std::sin(yaw), 0.0f, std::cos(yaw) };
	const float distance = previewRadius_ * kPreviewMargin / std::sin(kPreviewFovY * 0.5f);
	previewCamera_->transform_ = { { 1.0f, 1.0f, 1.0f }, { 0.0f, yaw, 0.0f }, previewCenter_ - forward * distance };
	previewCamera_->Update();
	previewCamera_->projectionMatrix_ = MakePerspectiveFovMatrix(kPreviewFovY, previewTexture_->GetAspect(), kPreviewNearClip, distance + previewRadius_ * 2.0f);

	// 光はカメラの向きから、少し上から当てる
	DirectionalLight light;
	light.direction = Normalize(Vector3{ forward.x, -kPreviewLightDown, forward.z });
	render.SetPreviewDirectionalLight(light);

	// レンダーテクスチャに描いて表示
	render.BeginRenderTexture(previewTexture_.get(), previewCamera_.get());
	render.DrawModel(previewModel_.get());
	render.EndRenderTexture();

	ImGui::Image((ImTextureID)previewTexture_->GetSRVHandle().ptr, ImVec2(kPreviewDisplaySize, kPreviewDisplaySize));
#else
	(void)w;
#endif
}

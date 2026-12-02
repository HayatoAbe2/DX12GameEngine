#include "EnemyEditor.h"
#include "Data/EnemySerializer.h"
#include "Data/WeaponSerializer.h"
#include "Editor/EditorFile.h"
#include "Editor/ModelAnimationNames.h"
#include "Editor/NameReferences.h"
#include <algorithm>
#include <filesystem>
#include <format>

#ifdef USE_IMGUI
#include "imgui.h"
#include "imgui_stdlib.h"
#include "Editor/EditorUtil.h"
#endif

namespace {
	constexpr const char* kEnemyFile = "Resources/Data/Enemies/Enemies.json";
	constexpr const char* kModelDir = "Resources/Models/Enemy";

	// 名前に使える文字(jsonのキーと、出現率ファイルの name に使うため)
	bool IsValidName(const std::string& name) {
		if (name.empty()) { return false; }
		return std::all_of(name.begin(), name.end(), [](unsigned char c) {
			return std::isalnum(c) || c == '_';
		});
	}

#ifdef USE_IMGUI
	// 「番号: 名前」の表示
	std::string DescribeAnimation(const std::vector<std::string>& names, int index) {
		if (index < 0) { return "(なし)"; }
		if (index >= int(names.size())) { return std::format("{}: (モデルにありません)", index); }
		return std::format("{}: {}", index, ModelAnimationNames::ShortName(names[index]));
	}

	// アニメーション1つ分の設定(名前の選択と、再生時間を指定するか)
	// names: モデルの中のアニメーション名(読めないときは空 → 番号で入力)
	// durations: アニメーションの元の長さ(秒。読めないときは空)
	// isAttack: 攻撃アニメーションなら、弾に合わせるタイミングも設定する
	void DrawAnimationSlot(const char* label, CharacterAnimation& anim, const std::vector<std::string>& names,
		const std::vector<float>& durations = {}, bool isAttack = false) {
		ImGui::PushID(label);
		ImGui::TextUnformatted(label);
		ImGui::Indent();

		if (names.empty()) {
			EditorUtil::DragInt("番号(-1:アニメーションなし)", &anim.index, 0.1f, -1, 64);
		} else {
			if (ImGui::BeginCombo("アニメーション", DescribeAnimation(names, anim.index).c_str())) {
				if (ImGui::Selectable("(なし)", anim.index < 0)) { anim.index = -1; }
				for (int i = 0; i < int(names.size()); ++i) {
					ImGui::PushID(i);
					if (ImGui::Selectable(DescribeAnimation(names, i).c_str(), anim.index == i)) { anim.index = i; }
					if (ImGui::IsItemHovered()) { ImGui::SetTooltip("%s", names[i].c_str()); }   // 元の名前(長いとき用)
					ImGui::PopID();
				}
				ImGui::EndCombo();
			}
			if (anim.index >= int(names.size())) {
				ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.4f, 1.0f), "モデルに %d 番のアニメーションがありません(0〜%d)", anim.index, int(names.size()) - 1);
			}
		}

		ImGui::BeginDisabled(anim.index < 0);
		bool fit = anim.duration > 0.0f;
		if (ImGui::Checkbox("再生時間を指定(速度を合わせる)", &fit)) { anim.duration = fit ? 1.0f : -1.0f; }
		if (fit) { EditorUtil::DragFloat("再生時間(秒)", &anim.duration, 0.01f, 0.05f, 60.0f); }

		// 元の長さ(分かるときだけ)
		const float original = (anim.index >= 0 && anim.index < int(durations.size())) ? durations[anim.index] : -1.0f;
		if (original > 0.0f) {
			ImGui::TextDisabled("元の長さ: %.2f秒", original);
		}

		// 攻撃: 弾が出るタイミングに合わせる
		if (isAttack) {
			bool sync = anim.fireTime >= 0.0f;
			if (ImGui::Checkbox("弾が出るタイミングに合わせる", &sync)) {
				anim.fireTime = sync ? (original > 0.0f ? original * 0.5f : 0.0f) : -1.0f;
			}
			if (ImGui::IsItemHovered()) {
				ImGui::SetTooltip("弾が出る瞬間に、アニメーションの指定の時間が来るように先に再生し始めます\n(オフなら弾が出た瞬間に最初から再生)");
			}
			if (sync) {
				const float maxTime = original > 0.0f ? original : 60.0f;
				EditorUtil::DragFloat("弾が出るタイミング(アニメーション内の秒)", &anim.fireTime, 0.01f, 0.0f, maxTime, "%.2f");

				// 実際に何秒前から再生するか(再生時間の指定込み)
				float speed = 1.0f;
				if (anim.duration > 0.0f && original > 0.0f) { speed = original / anim.duration; }
				ImGui::TextDisabled("弾が出る %.2f 秒前から再生(クールタイムより長いと途中から再生)", anim.fireTime / speed);
				if (original > 0.0f && anim.fireTime > original) {
					ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.4f, 1.0f), "アニメーションの長さ(%.2f秒)を超えています", original);
				}
			}
		}
		ImGui::EndDisabled();

		ImGui::Unindent();
		ImGui::PopID();
	}
#endif
}

EnemyEditor::EnemyEditor() {
	Scan();
}

const std::vector<float>& EnemyEditor::AnimationDurations(const std::string& modelName) {
	auto it = animationDurations_.find(modelName);
	if (it == animationDurations_.end()) {
		it = animationDurations_.emplace(modelName, ModelAnimationNames::ReadDurations(std::string(kModelDir) + "/" + modelName)).first;
	}
	return it->second;
}

const std::vector<std::string>& EnemyEditor::AnimationNames(const std::string& modelName) {
	auto it = animationNames_.find(modelName);
	if (it == animationNames_.end()) {
		it = animationNames_.emplace(modelName, ModelAnimationNames::Read(std::string(kModelDir) + "/" + modelName)).first;
	}
	return it->second;
}

std::string EnemyEditor::Snapshot(const EnemyData& data) {
	return EnemySerializer::ToJson(data).dump();
}

EnemyEditor::Entry* EnemyEditor::Selected() {
	if (selected_ < 0 || selected_ >= int(entries_.size())) { return nullptr; }
	return &entries_[selected_];
}

void EnemyEditor::Scan() {
	const std::string selectedKey = Selected() ? Selected()->key : std::string();
	entries_.clear();
	selected_ = -1;
	models_ = EditorFile::ListFiles(kModelDir, { ".obj", ".glb", ".gltf" });
	animationNames_.clear();
	animationDurations_.clear();

	nlohmann::ordered_json root;
	if (!EditorFile::ReadJson(kEnemyFile, root) || !root.is_object()) {
		status_ = std::string("読み込めませんでした: ") + kEnemyFile;
		return;
	}

	for (const auto& [key, value] : root.items()) {
		if (!value.is_object()) { continue; }
		Entry entry;
		entry.key = key;
		entry.data = EnemySerializer::FromJson(nlohmann::json(value));
		entry.history.Reset(Snapshot(entry.data));
		entries_.push_back(std::move(entry));
	}

	for (int i = 0; i < int(entries_.size()); ++i) {
		if (entries_[i].key == selectedKey) { selected_ = i; }
	}
}

std::string EnemyEditor::CheckNewKey(const std::string& key) const {
	if (key.empty()) { return "名前を入力してください"; }
	if (!IsValidName(key)) { return "名前には英数字と _ だけが使えます"; }
	for (const auto& e : entries_) {
		if (e.key == key) { return "同じ名前の敵がいます"; }
	}
	return {};
}

void EnemyEditor::AddNew(const std::string& key) {
	Entry entry;
	entry.key = key;
	entry.data = EnemySerializer::FromJson(nlohmann::json::object());
	if (!models_.empty()) { entry.data.modelName = models_.front(); }
	entry.history.Reset(Snapshot(entry.data));
	entry.isNew = true;

	entries_.push_back(std::move(entry));
	selected_ = int(entries_.size()) - 1;
}

void EnemyEditor::Duplicate() {
	const Entry* source = Selected();
	if (!source) { return; }

	std::string key;
	for (int n = 1; n < 1000; ++n) {
		key = source->key + "_Copy" + (n > 1 ? std::to_string(n) : "");
		if (CheckNewKey(key).empty()) { break; }
	}

	Entry entry;
	entry.key = key;
	entry.data = source->data;
	entry.history.Reset(Snapshot(entry.data));
	entry.isNew = true;

	entries_.push_back(std::move(entry));
	selected_ = int(entries_.size()) - 1;
}

void EnemyEditor::DeleteSelected() {
	Entry* entry = Selected();
	if (!entry) { return; }

	if (!entry->isNew) {
		nlohmann::ordered_json root;
		if (!EditorFile::ReadJson(kEnemyFile, root)) {
			status_ = std::string("削除できませんでした(ファイルを読めません): ") + kEnemyFile;
			return;
		}
		root.erase(entry->key);
		if (!EditorFile::WriteJson(kEnemyFile, root)) {
			status_ = std::string("削除できませんでした(書き込めません): ") + kEnemyFile;
			return;
		}
		if (onApplied_) { onApplied_(); }
	}

	status_ = "削除しました: " + entry->key;
	entries_.erase(entries_.begin() + selected_);
	selected_ = -1;
}

bool EnemyEditor::Rename(const std::string& newKey, bool updateRefs) {
	Entry* entry = Selected();
	if (!entry) { return false; }
	const std::string oldKey = entry->key;

	// まだファイルに無いなら、メモリ上の名前を変えるだけ
	if (entry->isNew) {
		entry->key = newKey;
		status_ = "名前を変えました: " + oldKey + " → " + newKey;
		return true;
	}

	nlohmann::ordered_json root;
	if (!EditorFile::ReadJson(kEnemyFile, root) || !root.is_object() || !root.contains(oldKey)) {
		status_ = std::string("名前を変えられませんでした(ファイルを読めない、または中身が変わっています): ") + kEnemyFile;
		return false;
	}

	// 先に参照元(出現率のファイル)を書き換える。失敗したら何も変わらない
	if (updateRefs) {
		const NameReferences::Result r = NameReferences::FindOrRenameEnemyUsers(oldKey, newKey, true);
		if (!r.ok) { status_ = "名前を変えられませんでした: " + r.error; return false; }
	}

	// キーの位置は保ったまま、編集中の内容で差し替える(未保存の変更も一緒に保存される)
	nlohmann::ordered_json rebuilt = nlohmann::ordered_json::object();
	for (const auto& [key, value] : root.items()) {
		if (key == oldKey) { rebuilt[newKey] = EnemySerializer::ToJson(entry->data); } else { rebuilt[key] = value; }
	}
	if (!EditorFile::WriteJson(kEnemyFile, rebuilt)) {
		if (updateRefs) { NameReferences::FindOrRenameEnemyUsers(newKey, oldKey, true); }
		status_ = std::string("名前を変えられませんでした(書き込めません): ") + kEnemyFile;
		return false;
	}

	entry->key = newKey;
	entry->history.MarkSaved();
	status_ = "名前を変えました: " + oldKey + " → " + newKey;
	if (onApplied_) { onApplied_(); }
	return true;
}

bool EnemyEditor::Save(Entry& entry) {
	// 他の敵はそのまま残すため、いったん読み込んでから差し替える(新規は末尾に追加される)
	nlohmann::ordered_json root;
	if (!EditorFile::ReadJson(kEnemyFile, root)) {
		status_ = std::string("保存できませんでした(既存のファイルを読めません): ") + kEnemyFile;
		return false;
	}
	if (!root.is_object()) { root = nlohmann::ordered_json::object(); }

	root[entry.key] = EnemySerializer::ToJson(entry.data);
	if (!EditorFile::WriteJson(kEnemyFile, root)) {
		status_ = std::string("保存できませんでした(書き込めません): ") + kEnemyFile;
		return false;
	}

	entry.isNew = false;
	entry.history.MarkSaved();
	status_ = std::string("保存しました: ") + kEnemyFile;
	if (onApplied_) { onApplied_(); }
	return true;
}

void EnemyEditor::ApplySnapshot(Entry& entry, const std::string& snapshot) {
	try {
		entry.data = EnemySerializer::FromJson(nlohmann::json::parse(snapshot));
	} catch (...) {}
}

void EnemyEditor::Undo(Entry& entry) {
	if (auto snapshot = entry.history.Undo()) { ApplySnapshot(entry, *snapshot); }
}

void EnemyEditor::Redo(Entry& entry) {
	if (auto snapshot = entry.history.Redo()) { ApplySnapshot(entry, *snapshot); }
}

// ----------------------------------------------------------------
// 画面
// ----------------------------------------------------------------

void EnemyEditor::Draw(const std::vector<std::string>& enemyWeaponNames, const WeaponLookup& findWeapon) {
#ifdef USE_IMGUI
	ImGui::SetNextWindowSize(ImVec2(860.0f, 640.0f), ImGuiCond_FirstUseEver);
	if (!ImGui::Begin("敵エディタ")) {
		ImGui::End();
		return;
	}

	ImGui::BeginChild("list", ImVec2(210.0f, 0.0f), ImGuiChildFlags_Borders);
	DrawList();
	ImGui::EndChild();

	ImGui::SameLine();

	ImGui::BeginChild("editor", ImVec2(0.0f, 0.0f));
	if (Entry* entry = Selected()) {
		DrawEditor(*entry, enemyWeaponNames, findWeapon);
	} else {
		ImGui::TextDisabled("左の一覧から敵を選んでください");
	}
	ImGui::EndChild();

	DrawPopups();
	ImGui::End();
#endif
}

void EnemyEditor::DrawList() {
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

	if (ImGui::Button("再読込")) {
		const bool anyDirty = std::any_of(entries_.begin(), entries_.end(), [](const Entry& e) { return e.history.dirty || e.isNew; });
		if (anyDirty) { openReloadPopup_ = true; } else { Scan(); }
	}
	ImGui::Separator();

	for (int i = 0; i < int(entries_.size()); ++i) {
		const Entry& e = entries_[i];
		const std::string label = e.key + ((e.history.dirty || e.isNew) ? " *" : "") + "###" + e.key;
		if (ImGui::Selectable(label.c_str(), selected_ == i)) { selected_ = i; }
	}
#endif
}

void EnemyEditor::DrawPopups() {
#ifdef USE_IMGUI
	if (openNewPopup_) { ImGui::OpenPopup("新規の敵"); openNewPopup_ = false; newName_.clear(); }
	if (openDeletePopup_) { ImGui::OpenPopup("敵を削除"); openDeletePopup_ = false; }
	if (openRenamePopup_) {
		ImGui::OpenPopup("敵の名前変更");
		openRenamePopup_ = false;
		renameUpdateRefs_ = true;
		renameName_ = Selected() ? Selected()->key : std::string();
	}
	if (openReloadPopup_) { ImGui::OpenPopup("再読込の確認"); openReloadPopup_ = false; }

	if (ImGui::BeginPopupModal("新規の敵", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
		ImGui::InputText("名前", &newName_);
		const std::string problem = CheckNewKey(newName_);
		if (!problem.empty()) {
			ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.4f, 1.0f), "%s", problem.c_str());
		}

		ImGui::BeginDisabled(!problem.empty());
		if (ImGui::Button("作成")) {
			AddNew(newName_);
			ImGui::CloseCurrentPopup();
		}
		ImGui::EndDisabled();
		ImGui::SameLine();
		if (ImGui::Button("キャンセル")) { ImGui::CloseCurrentPopup(); }
		ImGui::EndPopup();
	}

	if (ImGui::BeginPopupModal("敵の名前変更", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
		if (const Entry* e = Selected()) {
			const std::string problem = (renameName_ == e->key) ? "今と同じ名前です" : CheckNewKey(renameName_);

			ImGui::Text("「%s」の新しい名前", e->key.c_str());
			ImGui::InputText("名前", &renameName_);
			if (!problem.empty()) {
				ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.4f, 1.0f), "%s", problem.c_str());
			}

			// この敵を使っている出現率ファイル
			const NameReferences::Result users = NameReferences::FindOrRenameEnemyUsers(e->key, std::string(), false);
			if (!users.locations.empty()) {
				ImGui::Checkbox("出現率のファイルも新しい名前に書き換える", &renameUpdateRefs_);
				for (const std::string& location : users.locations) { ImGui::BulletText("%s", location.c_str()); }
				if (!renameUpdateRefs_) {
					ImGui::TextColored(ImVec4(1.0f, 0.85f, 0.3f, 1.0f), "書き換えないと、これらのファイルでこの敵が出なくなります");
				}
			}
			if (!e->isNew) {
				ImGui::TextDisabled("編集中の内容も一緒に保存され、ゲームのデータが再読み込みされます。");
			}

			ImGui::BeginDisabled(!problem.empty());
			if (ImGui::Button("変更する")) {
				Rename(renameName_, renameUpdateRefs_);
				ImGui::CloseCurrentPopup();
			}
			ImGui::EndDisabled();
			ImGui::SameLine();
		}
		if (ImGui::Button("キャンセル")) { ImGui::CloseCurrentPopup(); }
		ImGui::EndPopup();
	}

	if (ImGui::BeginPopupModal("敵を削除", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
		if (const Entry* e = Selected()) {
			ImGui::Text("「%s」を削除します。", e->key.c_str());
			if (!e->isNew) { ImGui::TextDisabled("出現率のファイルがこの名前を使っていないか確認してください。"); }
		}
		if (ImGui::Button("削除する")) {
			DeleteSelected();
			ImGui::CloseCurrentPopup();
		}
		ImGui::SameLine();
		if (ImGui::Button("キャンセル")) { ImGui::CloseCurrentPopup(); }
		ImGui::EndPopup();
	}

	if (ImGui::BeginPopupModal("再読込の確認", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
		ImGui::TextUnformatted("保存していない変更は破棄されます。");
		if (ImGui::Button("再読込する")) {
			Scan();
			ImGui::CloseCurrentPopup();
		}
		ImGui::SameLine();
		if (ImGui::Button("キャンセル")) { ImGui::CloseCurrentPopup(); }
		ImGui::EndPopup();
	}
#endif
}

void EnemyEditor::DrawEditor(Entry& entry, const std::vector<std::string>& weaponNames, const WeaponLookup& findWeapon) {
#ifdef USE_IMGUI
	EnemyData& d = entry.data;
	EnemyStatus& s = d.status;

	// Ctrl+Z / Ctrl+Y(文字入力中は除く)
	if (ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) && !ImGui::IsAnyItemActive()) {
		const ImGuiIO& io = ImGui::GetIO();
		if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_Z, false)) {
			if (io.KeyShift) { Redo(entry); } else { Undo(entry); }
		} else if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_Y, false)) {
			Redo(entry);
		}
	}

	// ---- 検証(敵単体 + 武器との照合) ----
	std::vector<DataIssue> issues = EnemySerializer::Validate(d);
	for (const std::string& weaponName : d.weapons) {
		const bool known = std::find(weaponNames.begin(), weaponNames.end(), weaponName) != weaponNames.end();
		if (!known) {
			issues.push_back({ true, std::format("武器「{}」が見つかりません", weaponName) });
			continue;
		}
		const WeaponData* weapon = findWeapon ? findWeapon(weaponName) : nullptr;
		if (weapon && s.attackRadius > 0.0f) {
			const float range = WeaponSerializer::EstimateRange(*weapon);
			if (range < s.attackRadius) {
				issues.push_back({ false, std::format("武器「{}」の射程(目安 {:.1f})が攻撃範囲({:.1f})より短く、届きません", weaponName, range, s.attackRadius) });
			}
		}
	}
	if (!d.weapons.empty() && s.attackRadius <= 0.0f) {
		issues.push_back({ false, "攻撃範囲が0以下のため、武器を持っていても攻撃しません" });
	}
	if (d.weapons.empty() && s.attackRadius > 0.0f) {
		issues.push_back({ false, "武器が無いため、攻撃範囲に入っても攻撃しません" });
	}
	// アニメーションの番号がモデルの中にあるか(名前を読めたモデルだけ)
	{
		const std::vector<std::string>& animationNames = AnimationNames(d.modelName);
		const char* labels[static_cast<int>(EnemyAnimations::Count)] = { "待機", "攻撃", "死亡", "被弾" };
		if (!animationNames.empty()) {
			for (int j = 0; j < static_cast<int>(EnemyAnimations::Count); ++j) {
				if (d.animations[j].index >= int(animationNames.size())) {
					issues.push_back({ false, std::format("{}アニメーションの番号({})がモデルにありません(0〜{})", labels[j], d.animations[j].index, int(animationNames.size()) - 1) });
				}
			}
		}

		// 弾に合わせるタイミングがアニメーションの長さを超えていないか
		const CharacterAnimation& attack = d.animations[static_cast<int>(EnemyAnimations::Attack)];
		const std::vector<float>& durations = AnimationDurations(d.modelName);
		if (attack.index >= 0 && attack.fireTime >= 0.0f && attack.index < int(durations.size()) &&
			durations[attack.index] > 0.0f && attack.fireTime > durations[attack.index]) {
			issues.push_back({ false, std::format("攻撃アニメーションの弾のタイミング({:.2f}秒)が長さ({:.2f}秒)を超えています(最後のポーズで合わせます)", attack.fireTime, durations[attack.index]) });
		}
	}
	const bool hasError = std::any_of(issues.begin(), issues.end(), [](const DataIssue& i) { return i.isError; });

	// ---- ヘッダ ----
	ImGui::Text("%s", entry.key.c_str());
	if (entry.isNew) { ImGui::SameLine(); ImGui::TextDisabled("(未保存の新規)"); }

	ImGui::BeginDisabled(hasError);
	if (ImGui::Button("保存して反映")) { Save(entry); }
	ImGui::EndDisabled();
	if (hasError && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
		ImGui::SetTooltip("エラーを直すと保存できます");
	}

	ImGui::SameLine();
	ImGui::BeginDisabled(entry.history.undo.empty());
	if (ImGui::Button("元に戻す")) { Undo(entry); }
	ImGui::EndDisabled();
	ImGui::SameLine();
	ImGui::BeginDisabled(entry.history.redo.empty());
	if (ImGui::Button("やり直す")) { Redo(entry); }
	ImGui::EndDisabled();
	ImGui::SameLine();
	if (entry.history.dirty || entry.isNew) { ImGui::TextColored(ImVec4(1.0f, 0.85f, 0.3f, 1.0f), "未保存の変更あり"); }

	// ---- テスト用:この敵をプレイヤーの近くに出す ----
	if (onSpawn_) {
		const bool needSave = entry.history.dirty || entry.isNew;
		ImGui::BeginDisabled(hasError);
		if (ImGui::Button(needSave ? "保存してプレイヤーの近くに出す" : "プレイヤーの近くに出す")) {
			// 保存すると敵データが再読み込みされ、編集した内容で出る
			if (!needSave || Save(entry)) { onSpawn_(entry.key); }
		}
		ImGui::EndDisabled();
	}

	if (!status_.empty()) { ImGui::TextDisabled("%s", status_.c_str()); }
	EditorUtil::DrawIssues(issues);
	ImGui::Separator();

	// ===== モデルとアニメーション =====
	if (ImGui::CollapsingHeader("モデル、アニメーション", ImGuiTreeNodeFlags_DefaultOpen)) {
		ImGui::SeparatorText("モデル");
		const char* preview = d.modelName.empty() ? "(未選択)" : d.modelName.c_str();
		if (ImGui::BeginCombo("モデル", preview)) {
			for (const std::string& model : models_) {
				const bool selected = (model == d.modelName);
				if (ImGui::Selectable(model.c_str(), selected)) { d.modelName = model; }
				if (selected) { ImGui::SetItemDefaultFocus(); }
			}
			ImGui::EndCombo();
		}
		if (!d.modelName.empty() && std::find(models_.begin(), models_.end(), d.modelName) == models_.end()) {
			ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.4f, 1.0f), "%s にモデルが見つかりません", kModelDir);
		}

		ImGui::SeparatorText("アニメーション");
		const std::vector<std::string>& animationNames = AnimationNames(d.modelName);
		if (!d.modelName.empty() && animationNames.empty()) {
			ImGui::TextDisabled("このモデルのアニメーション名は読めません(アニメーションが無い、または glb / gltf 以外)");
		}
		DrawAnimationSlot("待機", d.animations[static_cast<int>(EnemyAnimations::Idle)], animationNames, AnimationDurations(d.modelName));
		DrawAnimationSlot("攻撃", d.animations[static_cast<int>(EnemyAnimations::Attack)], animationNames, AnimationDurations(d.modelName), true);
		DrawAnimationSlot("死亡", d.animations[static_cast<int>(EnemyAnimations::Dead)], animationNames, AnimationDurations(d.modelName));
		DrawAnimationSlot("被弾", d.animations[static_cast<int>(EnemyAnimations::Hit)], animationNames, AnimationDurations(d.modelName));
	}

	// ===== パラメータ =====
	if (ImGui::CollapsingHeader("パラメータ", ImGuiTreeNodeFlags_DefaultOpen)) {
		// ステータス
		ImGui::SeparatorText("ステータス");
		{
			EditorUtil::DragFloat("HP", &s.hp, 0.5f, 0.0f, 100000.0f, "%.1f");
			EditorUtil::DragFloat("大きさ(半径)", &s.radius, 0.01f, 0.0f, 20.0f);
			EditorUtil::DragFloat("移動速度", &s.moveSpeed, 0.05f, 0.0f, 100.0f);
			EditorUtil::DragFloat("発見範囲", &s.defaultSearchRadius, 0.5f, 0.0f, 1000.0f, "%.1f");
			EditorUtil::DragFloat("攻撃範囲", &s.attackRadius, 0.1f, -1.0f, 1000.0f, "%.1f");
			EditorUtil::DragFloat("スタン耐性", &s.stunResist, 0.1f, 0.0f, 100.0f, "%.1f");
			ImGui::Checkbox("飛行", &s.canFly);

			ContactDamage contactDefault{};
			contactDefault.damage = 3.0f;
			EditorUtil::Section("接触ダメージ", s.traits.contactDamage, contactDefault, [](ContactDamage& c) {
				EditorUtil::DragFloat("ダメージ", &c.damage, 0.1f, 0.0f, 1000.0f, "%.1f");
			});
		}

		// 出現数
		ImGui::SeparatorText("出現数");
		{
			EditorUtil::DragInt("最小", &d.minSpawnCount, 0.1f, 1, 100);
			EditorUtil::DragInt("最大", &d.maxSpawnCount, 0.1f, 1, 100);
		}

		// 武器
		ImGui::SeparatorText("武器");
		{
			int removeIndex = -1;
			int swapIndex = -1;   // swapIndex と swapIndex+1 を入れ替える

			for (int i = 0; i < int(d.weapons.size()); ++i) {
				ImGui::PushID(i);
				std::string& current = d.weapons[i];

				ImGui::SetNextItemWidth(220.0f);
				if (ImGui::BeginCombo("##weapon", current.empty() ? "(未選択)" : current.c_str())) {
					for (const std::string& name : weaponNames) {
						const bool selected = (name == current);
						if (ImGui::Selectable(name.c_str(), selected)) { current = name; }
						if (selected) { ImGui::SetItemDefaultFocus(); }
					}
					ImGui::EndCombo();
				}
				ImGui::SameLine();
				ImGui::BeginDisabled(i == 0);
				if (ImGui::ArrowButton("##up", ImGuiDir_Up)) { swapIndex = i - 1; }
				ImGui::EndDisabled();
				ImGui::SameLine();
				ImGui::BeginDisabled(i + 1 >= int(d.weapons.size()));
				if (ImGui::ArrowButton("##down", ImGuiDir_Down)) { swapIndex = i; }
				ImGui::EndDisabled();
				ImGui::SameLine();
				if (ImGui::Button("削除")) { removeIndex = i; }

				// 武器の目安
				if (const WeaponData* weapon = findWeapon ? findWeapon(current) : nullptr) {
					const float range = WeaponSerializer::EstimateRange(*weapon);
					if (range >= WeaponSerializer::kMaxRange) {
						ImGui::TextDisabled("    射程: 壁まで / ダメージ %.1f", weapon->bullet.damage);
					} else {
						ImGui::TextDisabled("    射程: %.1f / ダメージ %.1f", range, weapon->bullet.damage);
					}
				}
				ImGui::PopID();
			}

			if (removeIndex >= 0) { d.weapons.erase(d.weapons.begin() + removeIndex); }
			if (swapIndex >= 0) { std::swap(d.weapons[swapIndex], d.weapons[swapIndex + 1]); }

			ImGui::BeginDisabled(weaponNames.empty());
			if (ImGui::Button("武器を追加")) { d.weapons.push_back(weaponNames.front()); }
			ImGui::EndDisabled();

			// 武器が2つ以上のとき: 何回攻撃したら次の武器に切り替えるか(上から順に繰り返す)
			if (d.weapons.size() > 1) {
				ImGui::SeparatorText("武器の切り替え");
				EditorUtil::DragInt("最小回数", &d.weaponSwitch.minAttacks, 0.1f, 1, 100);
				EditorUtil::DragInt("最大回数", &d.weaponSwitch.maxAttacks, 0.1f, 1, 100);
				if (d.weaponSwitch.minAttacks == d.weaponSwitch.maxAttacks) {
					ImGui::TextDisabled("%d回攻撃するごとに、次の武器へ切り替えます", d.weaponSwitch.minAttacks);
				} else {
					ImGui::TextDisabled("%d〜%d回の間でランダムに決めて、次の武器へ切り替えます", d.weaponSwitch.minAttacks, d.weaponSwitch.maxAttacks);
				}
			}
		}
	}

	// 操作が終わったタイミングで履歴に積む(ドラッグ・入力中は積まない)
	if (!ImGui::IsAnyItemActive()) {
		entry.history.Commit(Snapshot(d));
	}
#endif
}

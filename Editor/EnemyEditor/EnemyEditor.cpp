#include "EnemyEditor.h"
#include "Data/EnemySerializer.h"
#include "Data/WeaponSerializer.h"
#include "Objects/Attack/AttackCatalog.h"
#include "Editor/EditorFile.h"
#include "Editor/ModelAnimationNames.h"
#include "Editor/NameReferences.h"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <format>
#include <limits>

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

	// 攻撃の射程の目安(いちばん遠くまで届く発射。範囲攻撃は相手の足元に置き、召喚は相手に届かなくてよいので、制限なし)
	float EstimateRange(const AttackData& attack) {
		float range = 0.0f;
		for (const AttackShot& shot : attack.shots) {
			if (std::holds_alternative<AreaShape>(shot.shape) || !shot.UsesBullet()) { return WeaponSerializer::kMaxRange; }
			range = (std::max)(range, WeaponSerializer::EstimateRange(shot.bullet));
		}
		return range;
	}

	// 使っている攻撃の名前を変える(すべての段階)
	void ReplaceAttackName(EnemyData& data, const std::string& oldName, const std::string& newName) {
		for (AttackPhase& phase : data.attackPhases) {
			std::replace(phase.attacks.begin(), phase.attacks.end(), oldName, newName);
		}
	}

#ifdef USE_IMGUI
	// 攻撃の段階の入力範囲
	constexpr float kPercent = 100.0f;
	constexpr float kMinPhaseHpPercent = 1.0f;
	constexpr float kMaxPhaseHpPercent = 99.0f;
	constexpr float kNewPhaseHpScale = 0.5f;	// 追加した段階のHP(前の段階の何倍か)
	constexpr float kMinPhaseRate = 0.1f;
	constexpr float kMaxPhaseRate = 5.0f;
	constexpr float kAttackNameWidth = 220.0f;

	// 攻撃の選び方の表示名(AttackOrder の順)
	constexpr const char* kAttackOrderLabels[] = { "上から順に", "ランダム" };
	static_assert(std::size(kAttackOrderLabels) == size_t(AttackOrder::Count));

	// 攻撃の目安(表示名・1発のダメージ・射程)
	void DrawAttackSummary(const AttackData& attack) {
		if (attack.shots.empty()) { return; }
		float minDamage = (std::numeric_limits<float>::max)();
		float maxDamage = 0.0f;
		std::string summonText;
		bool hasBullet = false;
		for (const AttackShot& shot : attack.shots) {
			if (const SummonShape* summon = std::get_if<SummonShape>(&shot.shape)) {
				summonText += std::format(" / {}を{}体召喚", summon->enemyName, summon->enemyCount);
				continue;
			}
			hasBullet = true;
			minDamage = (std::min)(minDamage, shot.bullet.damage);
			maxDamage = (std::max)(maxDamage, shot.bullet.damage);
		}
		if (!hasBullet) {
			ImGui::TextDisabled("    %s%s", attack.name.c_str(), summonText.c_str());
			return;
		}
		const std::string damage = minDamage == maxDamage ? std::format("{:.1f}", minDamage) : std::format("{:.1f}〜{:.1f}", minDamage, maxDamage);
		const float range = EstimateRange(attack);
		const std::string rangeText = range >= WeaponSerializer::kMaxRange ? "制限なし" : std::format("{:.1f}", range);
		ImGui::TextDisabled("    %s / ダメージ %s / 射程 %s%s", attack.name.c_str(), damage.c_str(), rangeText.c_str(), summonText.c_str());
	}

	// 使う攻撃の一覧(選択・並べ替え・削除・追加)
	void DrawAttackList(std::vector<std::string>& attacks, const std::vector<std::string>& attackNames) {
		int removeIndex = -1;
		int swapIndex = -1;   // swapIndex と swapIndex+1 を入れ替える
		const int count = int(attacks.size());
		for (int i = 0; i < count; ++i) {
			ImGui::PushID(i);
			std::string& current = attacks[i];
			ImGui::SetNextItemWidth(kAttackNameWidth);
			if (ImGui::BeginCombo("##attack", current.c_str())) {
				for (const std::string& name : attackNames) {
					const bool selected = (name == current);
					if (ImGui::Selectable(name.c_str(), selected)) { current = name; }
					if (selected) { ImGui::SetItemDefaultFocus(); }
				}
				ImGui::EndCombo();
			}
			ImGui::SameLine();
			ImGui::BeginDisabled(i == 0);
			if (ImGui::ArrowButton("##attackUp", ImGuiDir_Up)) { swapIndex = i - 1; }
			ImGui::EndDisabled();
			ImGui::SameLine();
			ImGui::BeginDisabled(i + 1 >= count);
			if (ImGui::ArrowButton("##attackDown", ImGuiDir_Down)) { swapIndex = i; }
			ImGui::EndDisabled();
			ImGui::SameLine();
			if (ImGui::Button("削除")) { removeIndex = i; }
			if (const auto attack = AttackCatalog::Find(current)) { DrawAttackSummary(*attack); }
			ImGui::PopID();
		}
		if (removeIndex >= 0) { attacks.erase(attacks.begin() + removeIndex); }
		if (swapIndex >= 0) { std::swap(attacks[swapIndex], attacks[swapIndex + 1]); }

		ImGui::BeginDisabled(attackNames.empty());
		if (ImGui::Button("攻撃を追加")) { attacks.push_back(attackNames.front()); }
		ImGui::EndDisabled();
	}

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
				ImGui::TextColored(EditorUtil::kErrorColor, "モデルに %d 番のアニメーションがありません(0〜%d)", anim.index, int(names.size()) - 1);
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
					ImGui::TextColored(EditorUtil::kErrorColor, "アニメーションの長さ(%.2f秒)を超えています", original);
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

	// 先に参照元(出現率のファイルと、召喚する攻撃)を書き換える。失敗したら何も変わらない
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
	if (updateRefs && onEnemyRenamed_) { onEnemyRenamed_(oldKey, newKey); }
	if (onApplied_) { onApplied_(); }
	return true;
}

void EnemyEditor::RenameAttack(const std::string& oldName, const std::string& newName) {
	for (Entry& entry : entries_) {
		ReplaceAttackName(entry.data, oldName, newName);
		entry.history.Transform([&](const std::string& snapshot) {
			EnemyData data = EnemySerializer::FromJson(nlohmann::json::parse(snapshot));
			ReplaceAttackName(data, oldName, newName);
			return Snapshot(data);
			});
	}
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

void EnemyEditor::Draw() {
#ifdef USE_IMGUI
	EditorUtil::Window window("敵エディタ", ImVec2(860.0f, 640.0f));
	if (!window) { return; }

	ImGui::BeginChild("list", ImVec2(210.0f, 0.0f), ImGuiChildFlags_Borders);
	DrawList();
	ImGui::EndChild();

	ImGui::SameLine();

	ImGui::BeginChild("editor", ImVec2(0.0f, 0.0f));
	if (Entry* entry = Selected()) {
		DrawEditor(*entry);
	} else {
		ImGui::TextDisabled("左の一覧から敵を選んでください");
	}
	ImGui::EndChild();

	DrawPopups();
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

	const bool anyDirty = std::any_of(entries_.begin(), entries_.end(), [](const Entry& e) { return e.history.dirty || e.isNew; });
	if (EditorUtil::ReloadButton(anyDirty, openReloadPopup_)) { Scan(); }
	ImGui::Separator();

	for (int i = 0; i < int(entries_.size()); ++i) {
		const Entry& e = entries_[i];
		const std::string label = EditorUtil::DirtyLabel(e.key, e.history.dirty || e.isNew);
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

	if (ImGui::BeginPopupModal("新規の敵", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
		ImGui::InputText("名前", &newName_);
		const std::string problem = CheckNewKey(newName_);
		if (!problem.empty()) {
			ImGui::TextColored(EditorUtil::kErrorColor, "%s", problem.c_str());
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
				ImGui::TextColored(EditorUtil::kErrorColor, "%s", problem.c_str());
			}

			// この敵を使っている出現率ファイルと、召喚する攻撃
			const NameReferences::Result users = NameReferences::FindOrRenameEnemyUsers(e->key, std::string(), false);
			if (!users.locations.empty()) {
				ImGui::Checkbox("使っている場所も新しい名前に書き換える", &renameUpdateRefs_);
				for (const std::string& location : users.locations) { ImGui::BulletText("%s", location.c_str()); }
				if (!renameUpdateRefs_) {
					ImGui::TextColored(EditorUtil::kWarnColor, "書き換えないと、これらの場所でこの敵が出なくなります");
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
			if (!e->isNew) { ImGui::TextDisabled("出現率のファイルと、召喚する攻撃がこの名前を使っていないか確認してください。"); }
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

void EnemyEditor::DrawEditor(Entry& entry) {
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

	// ---- 検証(敵単体 + 攻撃との照合) ----
	std::vector<DataIssue> issues = EnemySerializer::Validate(d);
	std::vector<std::string> usedAttacks; // すべての段階で使う攻撃(重なりは1つにまとめる)
	for (const AttackPhase& phase : d.attackPhases) {
		for (const std::string& name : phase.attacks) {
			if (std::find(usedAttacks.begin(), usedAttacks.end(), name) == usedAttacks.end()) { usedAttacks.push_back(name); }
		}
	}
	for (const std::string& attackName : usedAttacks) {
		const std::shared_ptr<const AttackData> attack = AttackCatalog::Find(attackName);
		if (!attack) {
			issues.push_back({ true, std::format("攻撃「{}」が見つかりません", attackName) });
			continue;
		}
		const float range = EstimateRange(*attack);
		if (s.attackRadius > 0.0f && range < s.attackRadius) {
			issues.push_back({ false, std::format("攻撃「{}」の射程(目安 {:.1f})が攻撃範囲({:.1f})より短く、届きません", attackName, range, s.attackRadius) });
		}
	}
	const bool hasAttack = d.HasAttack();
	if (hasAttack && s.attackRadius <= 0.0f) {
		issues.push_back({ false, "攻撃範囲が0以下のため、攻撃を設定しても攻撃しません" });
	}
	if (!hasAttack && s.attackRadius > 0.0f) {
		issues.push_back({ false, "攻撃が無いため、攻撃範囲に入っても攻撃しません" });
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
	const bool hasError = EditorUtil::HasError(issues);

	// ---- ヘッダ ----
	ImGui::Text("%s", entry.key.c_str());
	if (entry.isNew) { ImGui::SameLine(); ImGui::TextDisabled("(未保存の新規)"); }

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

	// ---- テスト用:この敵をプレイヤーの近くに出す ----
	DrawSpawnButton(entry, "プレイヤーの近くに出す", 1.0f, hasError);

	EditorUtil::Status(status_);
	EditorUtil::DrawIssues(issues);
	ImGui::Separator();

	// ===== 表示名 =====
	if (ImGui::CollapsingHeader("表示名", ImGuiTreeNodeFlags_DefaultOpen)) {
		ImGui::InputText("名前##display", &d.displayName);
		ImGui::InputText("肩書き", &d.title);
		EditorUtil::Note("ボスの部屋に出たとき、HPバーと一緒に出します。名前が空なら、登録名を出します");
	}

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
			ImGui::TextColored(EditorUtil::kErrorColor, "%s にモデルが見つかりません", kModelDir);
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
			ImGui::Checkbox("固定(その場から動かない)", &s.isFixed);
			if (ImGui::IsItemHovered()) { ImGui::SetTooltip("歩かず、押されてもノックバックでも動きません。移動速度は使いません\nプレイヤーを見つけた後は、壁越しでも攻撃します"); }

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
	}

	// ===== 攻撃 =====
	if (ImGui::CollapsingHeader("攻撃", ImGuiTreeNodeFlags_DefaultOpen)) { DrawAttackPhases(entry, hasError); }

	// 操作が終わったタイミングで履歴に積む(ドラッグ・入力中は積まない)
	if (!ImGui::IsAnyItemActive()) {
		entry.history.Commit(Snapshot(d));
	}
#endif
}

void EnemyEditor::DrawSpawnButton(Entry& entry, const char* label, float hpRate, bool hasError) {
#ifdef USE_IMGUI
	if (!onSpawn_) { return; }
	const bool needSave = entry.history.dirty || entry.isNew;
	ImGui::BeginDisabled(hasError);
	if (ImGui::Button((needSave ? std::string("保存して") + label : std::string(label)).c_str())) {
		// 文字を打った直後に押されると、変更がまだ履歴に無いので、ここで確定する
		entry.history.Commit(Snapshot(entry.data));
		// 保存すると敵データが再読み込みされ、編集した内容で出る
		if ((!entry.history.dirty && !entry.isNew) || Save(entry)) { onSpawn_(entry.key, hpRate); }
	}
	ImGui::EndDisabled();
#endif
}

void EnemyEditor::DrawAttackPhases(Entry& entry, bool hasError) {
#ifdef USE_IMGUI
	std::vector<AttackPhase>& phases = entry.data.attackPhases;
	const std::vector<std::string> attackNames = AttackCatalog::GetNames();
	int removePhase = -1;

	ImGui::PushID("attacks"); // ほかの一覧のボタンとIDが重ならないように
	for (int i = 0; i < int(phases.size()); ++i) {
		AttackPhase& phase = phases[i];
		ImGui::PushID(i);

		const bool isFirst = (i == 0);
		ImGui::SeparatorText(isFirst ? "段階1(最初)" : std::format("段階{}(HP {:.0f}%以下)", i + 1, phase.hpRate * kPercent).c_str());
		if (!isFirst) {
			float percent = phase.hpRate * kPercent;
			if (EditorUtil::DragFloat("HPがこの割合以下で入る(%)", &percent, 0.5f, kMinPhaseHpPercent, kMaxPhaseHpPercent, "%.0f")) {
				phase.hpRate = std::round(percent) / kPercent;
			}
			EditorUtil::DragFloat("攻撃の間の待ち時間(倍)", &phase.waitTimeRate, 0.01f, kMinPhaseRate, kMaxPhaseRate);
			EditorUtil::DragFloat("移動速度(倍)", &phase.moveSpeedRate, 0.01f, kMinPhaseRate, kMaxPhaseRate);
		}

		int order = int(phase.order);
		if (ImGui::Combo("選び方", &order, kAttackOrderLabels, int(std::size(kAttackOrderLabels)))) { phase.order = AttackOrder(order); }
		EditorUtil::Note(phase.order == AttackOrder::Random
			? "同じ攻撃は続けて使いません。同じ攻撃を多く並べるほど、選ばれやすくなります"
			: "同じ攻撃を続けて使わせたいときは、続けて並べます");
		DrawAttackList(phase.attacks, attackNames);

		if (!isFirst) {
			DrawSpawnButton(entry, "この段階のHPで出す", phase.hpRate, hasError);
			ImGui::SameLine();
			if (ImGui::Button("この段階を削除")) { removePhase = i; }
		}
		ImGui::PopID();
	}

	ImGui::Separator();
	if (removePhase >= 0) { phases.erase(phases.begin() + removePhase); }
	if (ImGui::Button("HPで変わる段階を追加")) {
		AttackPhase phase = phases.back(); // 前の段階の内容から始める
		phase.hpRate = (std::max)(std::round(phase.hpRate * kNewPhaseHpScale * kPercent), kMinPhaseHpPercent) / kPercent;
		phases.push_back(std::move(phase));
	}
	EditorUtil::Note("HPが減ると次の段階へ進み、回復しても戻りません。攻撃の途中でHPが減ったときは、その攻撃が終わってから進みます");
	ImGui::PopID();
#endif
}

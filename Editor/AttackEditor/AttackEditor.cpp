#include "AttackEditor.h"
#include "Data/AttackSerializer.h"
#include "Data/WeaponSerializer.h"
#include "Editor/NameReferences.h"
#include "Objects/Attack/AttackTester.h"
#include <algorithm>
#include <array>
#include <format>

#ifdef USE_IMGUI
#include "imgui.h"
#include "imgui_stdlib.h"
#include "Editor/BulletFields/BulletFields.h"
#include "Editor/DataFieldInput.h"
#include "Editor/EditorUtil.h"
#endif

namespace {
	bool UsesBullet(const AttackData& attack, const std::string& bulletKey) {
		return std::any_of(attack.shots.begin(), attack.shots.end(), [&](const AttackShot& shot) { return shot.UsesBullet() && shot.bulletName == bulletKey; });
	}

	void ReplaceBulletName(AttackData& attack, const std::string& oldName, const std::string& newName) {
		for (AttackShot& shot : attack.shots) {
			if (shot.bulletName == oldName) { shot.bulletName = newName; }
		}
	}

#ifdef USE_IMGUI
	constexpr float kListWidth = 210.0f;			// 左の一覧の幅
	constexpr float kTestDistanceWidth = 90.0f;		// 試し撃ちの距離の入力欄の幅
	constexpr float kMaxShotTime = 60.0f;			// 時間の入力の上限(秒)
	constexpr int kMaxRepeatCount = 500;			// 撃つ回数の入力の上限

	// 狙い方の表示名と説明(ShotAim の順)
	struct AimText { const char* label; const char* hint; };
	constexpr std::array<AimText, size_t(ShotAim::Count)> kAimTexts = { {
		{ "狙い続ける", "撃つたびに、そのときのプレイヤーを狙います" },
		{ "撃ち始めの向き", "攻撃を始めたときのプレイヤーの方向へ撃ち続けます" },
		{ "決まった向き", "プレイヤーに関係なく撃ちます(角度0で右、90で上)" },
	} };

	std::string Join(const std::vector<std::string>& names) {
		std::string text;
		for (const std::string& name : names) { text += (text.empty() ? "" : "、") + name; }
		return text;
	}

	// 一覧でのボタンの操作(追加・名前変更・削除は、確認が済んだときに返る)
	enum class ListAction { None, Add, Rename, Delete };

	// 左の一覧。findUsers: 選択中の名前を使っている場所(名前変更・削除の確認で出す)
	template <class Data>
	ListAction DrawList(JsonEntryList<Data>& list, std::string& nameInput, const std::function<std::vector<std::string>(const std::string&)>& findUsers) {
		ListAction action = ListAction::None;
		auto* selected = list.Selected();

		if (ImGui::Button("新規")) { nameInput.clear(); ImGui::OpenPopup("新規作成"); }
		ImGui::SameLine();
		ImGui::BeginDisabled(!selected);
		if (ImGui::Button("複製")) { list.DuplicateSelected(); }
		ImGui::SameLine();
		if (ImGui::Button("名前変更")) { nameInput = selected->key; ImGui::OpenPopup("名前の変更"); }
		ImGui::SameLine();
		if (ImGui::Button("削除")) { ImGui::OpenPopup("削除の確認"); }
		ImGui::EndDisabled();
		ImGui::Separator();

		const auto& entries = list.Entries();
		for (int i = 0; i < int(entries.size()); ++i) {
			const std::string label = EditorUtil::DirtyLabel(entries[i].key, entries[i].IsDirty());
			if (ImGui::Selectable(label.c_str(), list.GetSelectedIndex() == i)) { list.Select(i); }
		}

		// 名前の入力と、決定・キャンセルのボタン
		auto drawNameInput = [&](const char* okLabel, ListAction okAction) {
			ImGui::InputText("名前", &nameInput);
			const std::string problem = list.CheckNewKey(nameInput);
			if (!problem.empty()) { ImGui::TextColored(EditorUtil::kErrorColor, "%s", problem.c_str()); }
			ImGui::BeginDisabled(!problem.empty());
			if (ImGui::Button(okLabel)) { action = okAction; ImGui::CloseCurrentPopup(); }
			ImGui::EndDisabled();
			ImGui::SameLine();
			if (ImGui::Button(EditorUtil::kCancelLabel)) { ImGui::CloseCurrentPopup(); }
			};

		if (ImGui::BeginPopupModal("新規作成", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
			drawNameInput("作成", ListAction::Add);
			ImGui::EndPopup();
		}
		if (ImGui::BeginPopupModal("名前の変更", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
			if (selected) {
				ImGui::Text("「%s」の新しい名前", selected->key.c_str());
				const std::vector<std::string> users = findUsers(selected->key);
				if (!users.empty()) { ImGui::TextDisabled("使っている場所も書き換えます: %s", Join(users).c_str()); }
				drawNameInput("変更する", ListAction::Rename);
			} else {
				ImGui::CloseCurrentPopup();
			}
			ImGui::EndPopup();
		}
		if (ImGui::BeginPopupModal("削除の確認", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
			if (selected) {
				ImGui::Text("「%s」を削除します。", selected->key.c_str());
				const std::vector<std::string> users = findUsers(selected->key);
				if (!users.empty()) { ImGui::TextColored(EditorUtil::kErrorColor, "使われているため削除できません: %s", Join(users).c_str()); }
				ImGui::BeginDisabled(!users.empty());
				if (ImGui::Button("削除する")) { action = ListAction::Delete; ImGui::CloseCurrentPopup(); }
				ImGui::EndDisabled();
				ImGui::SameLine();
			}
			if (ImGui::Button(EditorUtil::kCancelLabel)) { ImGui::CloseCurrentPopup(); }
			ImGui::EndPopup();
		}
		return action;
	}

	// 名前・保存・元に戻す。保存が押されたら true
	template <class Data>
	bool DrawEntryHeader(JsonEntryList<Data>& list, typename JsonEntryList<Data>::Entry& entry, bool hasError) {
		// Ctrl+Z / Ctrl+Y(文字入力中は除く)
		if (ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) && !ImGui::IsAnyItemActive() && ImGui::GetIO().KeyCtrl) {
			const bool isShift = ImGui::GetIO().KeyShift;
			if (ImGui::IsKeyPressed(ImGuiKey_Z, false)) {
				if (isShift) { list.Redo(entry); } else { list.Undo(entry); }
			} else if (ImGui::IsKeyPressed(ImGuiKey_Y, false)) {
				list.Redo(entry);
			}
		}

		ImGui::TextUnformatted(entry.key.c_str());
		const bool save = EditorUtil::SaveButton("保存して反映", hasError);
		ImGui::SameLine();
		ImGui::BeginDisabled(entry.history.undo.empty());
		if (ImGui::Button("元に戻す")) { list.Undo(entry); }
		ImGui::EndDisabled();
		ImGui::SameLine();
		ImGui::BeginDisabled(entry.history.redo.empty());
		if (ImGui::Button("やり直す")) { list.Redo(entry); }
		ImGui::EndDisabled();
		EditorUtil::DirtyMark(entry.IsDirty());
		return save;
	}
#endif
}

AttackEditor::AttackEditor()
	: attacks_(AttackSerializer::kAttackFilePath, AttackSerializer::FromJson, AttackSerializer::ToJson),
	bullets_(AttackSerializer::kBulletFilePath,
		[](const std::string&, const nlohmann::json& j) { return WeaponSerializer::BulletFromJson(j); },
		WeaponSerializer::BulletToJson) {
	Reload();
}

void AttackEditor::SetTester(AttackTester* tester) {
	tester_ = tester;
	tester_->SetSource([this] { return MakeTestAttack(); });
}

std::shared_ptr<const AttackData> AttackEditor::MakeTestAttack() {
	const AttackList::Entry* entry = attacks_.Selected();
	if (!entry) { return nullptr; }
	for (const DataIssue& issue : ValidateAttack(entry->data)) {
		if (issue.isError) { return nullptr; }
	}

	auto attack = std::make_shared<AttackData>(entry->data);
	for (AttackShot& shot : attack->shots) {
		if (!shot.UsesBullet()) { continue; }
		shot.bullet = bullets_.Find(shot.bulletName)->data; // 無い弾は ValidateAttack でエラーになる
		shot.bullet.source = attack->name;
	}
	return attack;
}

std::vector<DataIssue> AttackEditor::ValidateAttack(const AttackData& attack) {
	std::vector<DataIssue> issues = AttackSerializer::Validate(attack);
	std::vector<std::string> checked; // 同じ弾の問題を何度も出さない
	const std::vector<std::string> enemyNames = enemyNames_ ? enemyNames_() : std::vector<std::string>();
	for (const AttackShot& shot : attack.shots) {
		if (const SummonShape* summon = std::get_if<SummonShape>(&shot.shape)) {
			if (std::find(enemyNames.begin(), enemyNames.end(), summon->enemyName) == enemyNames.end()) {
				issues.push_back({ true, std::format("召喚する敵「{}」が見つかりません", summon->enemyName) });
			}
			continue;
		}
		if (std::find(checked.begin(), checked.end(), shot.bulletName) != checked.end()) { continue; }
		checked.push_back(shot.bulletName);

		const BulletList::Entry* bullet = bullets_.Find(shot.bulletName);
		if (!bullet) {
			issues.push_back({ true, std::format("弾「{}」が見つかりません", shot.bulletName) });
			continue;
		}
		for (const DataIssue& issue : WeaponSerializer::ValidateBullet(bullet->data)) {
			issues.push_back({ issue.isError, std::format("弾「{}」: {}", shot.bulletName, issue.message) });
		}
	}
	return issues;
}

std::vector<std::string> AttackEditor::FindBulletUsers(const std::string& bulletKey) const {
	std::vector<std::string> users;
	for (const AttackList::Entry& entry : attacks_.Entries()) {
		if (UsesBullet(entry.data, bulletKey) || UsesBullet(attacks_.SavedData(entry), bulletKey)) { users.push_back(entry.key); }
	}
	return users;
}

void AttackEditor::Reload() {
	status_.clear();
	if (!attacks_.Load()) { status_ = attacks_.GetError(); }
	if (!bullets_.Load()) { status_ = bullets_.GetError(); }
}

bool AttackEditor::SaveAttack(AttackList::Entry& entry) {
	// 先に弾を保存する(攻撃だけ保存されて、弾が無い状態にならないように)
	std::string savedBullets;
	for (BulletList::Entry& bullet : bullets_.Entries()) {
		if (!bullet.IsDirty() || !UsesBullet(entry.data, bullet.key)) { continue; }
		if (!bullets_.Save(bullet)) { status_ = "保存できませんでした: " + bullets_.GetError(); return false; }
		savedBullets += "「" + bullet.key + "」";
	}
	if (!attacks_.Save(entry)) { status_ = "保存できませんでした: " + attacks_.GetError(); return false; }

	status_ = "保存しました: " + entry.key + (savedBullets.empty() ? "" : " と、使っている弾" + savedBullets);
	NotifyApplied();
	return true;
}

bool AttackEditor::SaveBullet(BulletList::Entry& entry) {
	if (!bullets_.Save(entry)) { status_ = "保存できませんでした: " + bullets_.GetError(); return false; }
	status_ = "保存しました: 弾 " + entry.key;
	NotifyApplied();
	return true;
}

void AttackEditor::RenameAttack(const std::string& newKey) {
	const std::string oldKey = attacks_.Selected()->key;

	// 先に、使っている敵のデータを書き換える
	const NameReferences::Result result = NameReferences::FindOrRenameAttackUsers(oldKey, newKey, true);
	if (!result.ok) { status_ = "名前を変えられませんでした: " + result.error; return; }
	if (!attacks_.RenameSelected(newKey)) {
		NameReferences::FindOrRenameAttackUsers(newKey, oldKey, true); // 元に戻す
		status_ = "名前を変えられませんでした: " + attacks_.GetError();
		return;
	}
	status_ = "名前を変えました: " + oldKey + " → " + newKey;
	if (onAttackRenamed_) { onAttackRenamed_(oldKey, newKey); }
	NotifyApplied();
}

void AttackEditor::RenameBullet(const std::string& newKey) {
	const std::string oldKey = bullets_.Selected()->key;

	// 先に、使っている攻撃のファイルを書き換える(攻撃の保存していない変更は、未保存のまま残す)
	nlohmann::ordered_json before;
	if (!EditorFile::ReadJson(attacks_.GetPath(), before)) {
		status_ = "名前を変えられませんでした(ファイルを読めません): " + attacks_.GetPath();
		return;
	}
	nlohmann::ordered_json after = before;
	for (auto& [key, attack] : after.items()) {
		if (!attack.is_object() || !attack.contains("shots")) { continue; }
		NameReferences::detail::ReplaceInArray(attack["shots"], oldKey, newKey, "bullet");
	}
	if (after != before && !EditorFile::WriteJson(attacks_.GetPath(), after)) {
		status_ = "名前を変えられませんでした(書き込めません): " + attacks_.GetPath();
		return;
	}
	if (!bullets_.RenameSelected(newKey)) {
		if (after != before) { EditorFile::WriteJson(attacks_.GetPath(), before); } // 元に戻す
		status_ = "名前を変えられませんでした: " + bullets_.GetError();
		return;
	}
	attacks_.TransformAll([&](AttackData& attack) { ReplaceBulletName(attack, oldKey, newKey); });
	status_ = "名前を変えました: 弾 " + oldKey + " → " + newKey;
	NotifyApplied();
}

void AttackEditor::RenameEnemy(const std::string& oldName, const std::string& newName) {
	attacks_.TransformAll([&](AttackData& attack) {
		for (AttackShot& shot : attack.shots) {
			SummonShape* summon = std::get_if<SummonShape>(&shot.shape);
			if (summon && summon->enemyName == oldName) { summon->enemyName = newName; }
		}
		});
}

// ----------------------------------------------------------------
// 画面
// ----------------------------------------------------------------

void AttackEditor::Draw() {
#ifdef USE_IMGUI
	EditorUtil::Window window("攻撃エディタ", ImVec2(860.0f, 640.0f));
	if (!window) { return; }

	DrawTestBar();
	EditorUtil::Status(status_);

	if (ImGui::BeginTabBar("tabs")) {
		if (ImGui::BeginTabItem("攻撃")) {
			DrawAttackTab();
			ImGui::EndTabItem();
		}
		if (ImGui::BeginTabItem("弾", nullptr, openBulletTab_ ? ImGuiTabItemFlags_SetSelected : ImGuiTabItemFlags_None)) {
			openBulletTab_ = false;
			DrawBulletTab();
			ImGui::EndTabItem();
		}
		ImGui::EndTabBar();
	}
	if (EditorUtil::ReloadConfirmPopup(openReloadPopup_)) { Reload(); }
#endif
}

void AttackEditor::DrawTestBar() {
#ifdef USE_IMGUI
	if (EditorUtil::ReloadButton(attacks_.AnyDirty() || bullets_.AnyDirty(), openReloadPopup_)) { Reload(); }
	if (!tester_) { return; }

	const AttackList::Entry* entry = attacks_.Selected();
	AttackTester::Settings& settings = tester_->GetSettings();

	ImGui::SameLine();
	ImGui::BeginDisabled(!entry || EditorUtil::HasError(ValidateAttack(entry->data)));
	if (ImGui::Button("試し撃ち")) { tester_->Start(); }
	ImGui::EndDisabled();
	if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
		ImGui::SetTooltip("選んでいる攻撃を、プレイヤーの奥側から撃ちます(保存していない変更も入ります)");
	}
	ImGui::SameLine();
	ImGui::BeginDisabled(!tester_->IsActive());
	if (ImGui::Button("止める")) { tester_->Stop(); }
	ImGui::EndDisabled();
	ImGui::SameLine();
	ImGui::Checkbox("くり返す", &settings.isRepeat);
	ImGui::SameLine();
	ImGui::Checkbox("ダメージなし", &settings.noDamage);
	ImGui::SameLine();
	ImGui::SetNextItemWidth(kTestDistanceWidth);
	EditorUtil::DragFloat("距離", &settings.distance, 0.05f, 1.0f, 30.0f, "%.1f");
	ImGui::SameLine();
	ImGui::TextDisabled("対象: %s", entry ? entry->data.name.c_str() : "(攻撃を選んでください)");
#endif
}

void AttackEditor::DrawAttackTab() {
#ifdef USE_IMGUI
	ImGui::BeginChild("list", ImVec2(kListWidth, 0.0f), ImGuiChildFlags_Borders);
	const ListAction action = DrawList(attacks_, nameInput_, [](const std::string& key) {
		return NameReferences::FindOrRenameAttackUsers(key, std::string(), false).locations;
		});
	ImGui::EndChild();

	switch (action) {
	case ListAction::Add: {
		AttackData attack;
		attack.name = nameInput_;
		AttackShot shot;
		if (!bullets_.Entries().empty()) { shot.bulletName = bullets_.Entries().front().key; }
		attack.shots.push_back(std::move(shot));
		attacks_.Add(nameInput_, std::move(attack));
		break;
	}
	case ListAction::Rename:
		RenameAttack(nameInput_);
		break;
	case ListAction::Delete: {
		const std::string key = attacks_.Selected()->key;
		if (attacks_.DeleteSelected()) {
			status_ = "削除しました: " + key;
			NotifyApplied();
		} else {
			status_ = "削除できませんでした: " + attacks_.GetError();
		}
		break;
	}
	default:
		break;
	}

	ImGui::SameLine();
	ImGui::BeginChild("editor", ImVec2(0.0f, 0.0f));
	if (AttackList::Entry* entry = attacks_.Selected()) {
		ImGui::PushID(entry->key.c_str());
		DrawAttack(*entry);
		ImGui::PopID();
	} else {
		ImGui::TextDisabled("左の一覧から攻撃を選んでください");
	}
	ImGui::EndChild();
#endif
}

void AttackEditor::DrawBulletTab() {
#ifdef USE_IMGUI
	ImGui::BeginChild("list", ImVec2(kListWidth, 0.0f), ImGuiChildFlags_Borders);
	const ListAction action = DrawList(bullets_, nameInput_, [this](const std::string& key) { return FindBulletUsers(key); });
	ImGui::EndChild();

	switch (action) {
	case ListAction::Add:
		bullets_.Add(nameInput_, WeaponSerializer::BulletFromJson(nlohmann::json::object()));
		break;
	case ListAction::Rename:
		RenameBullet(nameInput_);
		break;
	case ListAction::Delete: {
		const std::string key = bullets_.Selected()->key;
		if (bullets_.DeleteSelected()) {
			status_ = "削除しました: 弾 " + key;
			NotifyApplied();
		} else {
			status_ = "削除できませんでした: " + bullets_.GetError();
		}
		break;
	}
	default:
		break;
	}

	ImGui::SameLine();
	ImGui::BeginChild("editor", ImVec2(0.0f, 0.0f));
	if (BulletList::Entry* entry = bullets_.Selected()) {
		ImGui::PushID(entry->key.c_str());
		DrawBullet(*entry);
		ImGui::PopID();
	} else {
		ImGui::TextDisabled("左の一覧から弾を選んでください");
	}
	ImGui::EndChild();
#endif
}

void AttackEditor::DrawAttack([[maybe_unused]] AttackList::Entry& entry) {
#ifdef USE_IMGUI
	AttackData& attack = entry.data;
	const std::vector<DataIssue> issues = ValidateAttack(attack);
	if (DrawEntryHeader(attacks_, entry, EditorUtil::HasError(issues))) { SaveAttack(entry); }
	EditorUtil::DrawIssues(issues);
	ImGui::Separator();

	ImGui::InputText("表示名", &attack.name);
	EditorUtil::DragFloat("次の攻撃までの時間(秒)", &attack.waitTime, 0.01f, 0.0f, kMaxShotTime);
	EditorUtil::DragFloat("攻撃中の移動速度(倍率)", &attack.moveSpeedRate, 0.01f, 0.0f, 10.0f);

	// 目安
	float duration = 0.0f;
	int bulletCount = 0;
	double splitCount = 0.0;	// 分裂し終わったときの数
	for (const AttackShot& shot : attack.shots) {
		duration = (std::max)(duration, shot.startTime + shot.interval * float(shot.repeatCount - 1));
		const int count = std::visit([](const auto& shape) {
			if constexpr (requires { shape.count; }) { return shape.count; } else { return 0; }
			}, shot.shape);
		bulletCount += count * shot.repeatCount;
		const BulletList::Entry* bullet = bullets_.Find(shot.bulletName);
		splitCount += count * shot.repeatCount * (bullet ? GetSplitTotal(bullet->data.changes) : 1.0);
	}
	ImGui::TextDisabled("撃ち終わるまで %.2f秒 / 弾の合計 %d発", duration, bulletCount);
	if (splitCount > double(bulletCount)) {
		ImGui::SameLine();
		ImGui::TextDisabled("(分裂すると %.0f発)", splitCount);
	}

	DrawShots(attack);

	// 操作が終わったタイミングで履歴に積む(ドラッグ・入力中は積まない)
	if (!ImGui::IsAnyItemActive()) { attacks_.Commit(entry); }
#endif
}

void AttackEditor::DrawShots([[maybe_unused]] AttackData& attack) {
#ifdef USE_IMGUI
	ImGui::SeparatorText("発射(それぞれの時間で、同時に進む)");

	std::vector<AttackShot>& shots = attack.shots;
	const int count = int(shots.size());
	int removeIndex = -1;
	int duplicateIndex = -1;
	int swapIndex = -1;		// swapIndex と swapIndex+1 を入れ替える
	ImGui::PushID("shots");
	for (int i = 0; i < count; ++i) {
		ImGui::PushID(i);
		// ### から後ろだけがIDになるので、形や弾を変えても開いたまま
		const SummonShape* summon = std::get_if<SummonShape>(&shots[i].shape);
		const std::string label = std::format("発射{}: {} / {}###shot", i + 1, DataFieldInput::TypeLabel(shots[i].shape), summon ? summon->enemyName : shots[i].bulletName);
		if (ImGui::CollapsingHeader(label.c_str(), ImGuiTreeNodeFlags_DefaultOpen)) {
			ImGui::Indent();
			ImGui::BeginDisabled(i == 0);
			if (ImGui::ArrowButton("##up", ImGuiDir_Up)) { swapIndex = i - 1; }
			ImGui::EndDisabled();
			ImGui::SameLine();
			ImGui::BeginDisabled(i + 1 >= count);
			if (ImGui::ArrowButton("##down", ImGuiDir_Down)) { swapIndex = i; }
			ImGui::EndDisabled();
			ImGui::SameLine();
			if (ImGui::Button("複製")) { duplicateIndex = i; }
			ImGui::SameLine();
			if (ImGui::Button("削除")) { removeIndex = i; }
			DrawShot(shots[i]);
			ImGui::Unindent();
		}
		ImGui::PopID();
	}
	ImGui::PopID();

	if (swapIndex >= 0) { std::swap(shots[swapIndex], shots[swapIndex + 1]); }
	if (duplicateIndex >= 0) {
		AttackShot copy = shots[duplicateIndex];
		shots.insert(shots.begin() + duplicateIndex + 1, std::move(copy));
	}
	if (removeIndex >= 0) { shots.erase(shots.begin() + removeIndex); }

	if (ImGui::Button("発射を追加")) {
		AttackShot shot;
		if (!shots.empty() && !shots.back().bulletName.empty()) {
			shot.bulletName = shots.back().bulletName;
		} else if (!bullets_.Entries().empty()) {
			shot.bulletName = bullets_.Entries().front().key;
		}
		shots.push_back(std::move(shot));
	}
#endif
}

void AttackEditor::DrawShot([[maybe_unused]] AttackShot& shot) {
#ifdef USE_IMGUI
	// ---- 何を ----
	SummonShape* summon = std::get_if<SummonShape>(&shot.shape);
	if (summon) {
		if (ImGui::BeginCombo("召喚する敵", summon->enemyName.c_str())) {
			for (const std::string& name : enemyNames_ ? enemyNames_() : std::vector<std::string>()) {
				if (ImGui::Selectable(name.c_str(), name == summon->enemyName)) { summon->enemyName = name; }
			}
			ImGui::EndCombo();
		}
		EditorUtil::Note("試し撃ちでは召喚しません。敵エディタで、この攻撃を使う敵を出して確かめてください");
	} else if (ImGui::BeginCombo("弾", shot.bulletName.c_str())) {
		for (const BulletList::Entry& bullet : bullets_.Entries()) {
			if (ImGui::Selectable(bullet.key.c_str(), bullet.key == shot.bulletName)) { shot.bulletName = bullet.key; }
		}
		ImGui::EndCombo();
	}
	if (const BulletList::Entry* bullet = summon ? nullptr : bullets_.Find(shot.bulletName)) {
		const BulletData& b = bullet->data;
		ImGui::ColorButton("##color", ImVec4(b.color.x, b.color.y, b.color.z, b.color.w));
		ImGui::SameLine();
		if (ImGui::SmallButton("この弾を編集")) {
			bullets_.Select(shot.bulletName);
			openBulletTab_ = true;
		}
		ImGui::SameLine();
		ImGui::TextDisabled("ダメージ %.1f / 弾速 %.1f / 半径 %.2f", b.damage, b.speed, b.radius);
	}

	// ---- どう出すか ----
	DataFieldInput::Draw("形", shot.shape);

	// ---- いつ ----
	EditorUtil::DragFloat("撃ち始める時間(秒)", &shot.startTime, 0.01f, 0.0f, kMaxShotTime);
	EditorUtil::DragInt("撃つ回数", &shot.repeatCount, 0.1f, 1, kMaxRepeatCount);
	const bool isRepeat = shot.repeatCount > 1;
	if (isRepeat) { EditorUtil::DragFloat("撃つ間隔(秒)", &shot.interval, 0.005f, 0.0f, kMaxShotTime); }

	// ---- どこへ ----(召喚は狙わない)
	if (!shot.UsesBullet()) { return; }
	if (ImGui::BeginCombo("狙い方", kAimTexts[size_t(shot.aim)].label)) {
		for (size_t i = 0; i < kAimTexts.size(); ++i) {
			if (ImGui::Selectable(kAimTexts[i].label, size_t(shot.aim) == i)) { shot.aim = ShotAim(i); }
			if (ImGui::IsItemHovered()) { ImGui::SetTooltip("%s", kAimTexts[i].hint); }
		}
		ImGui::EndCombo();
	}
	// 範囲攻撃は相手の足元に置くので、向きと弾速は使わない
	if (std::holds_alternative<AreaShape>(shot.shape)) { return; }
	EditorUtil::DragFloat("角度をずらす(度)", &shot.angle, 0.5f, -360.0f, 360.0f, "%.1f");
	if (isRepeat) {
		EditorUtil::DragFloat("1回ごとに足す角度(度)", &shot.angleStep, 0.1f, -360.0f, 360.0f, "%.1f");
		EditorUtil::DragFloat("1回ごとに足す弾速", &shot.speedStep, 0.05f, -100.0f, 100.0f);
	}
#endif
}

void AttackEditor::DrawBullet([[maybe_unused]] BulletList::Entry& entry) {
#ifdef USE_IMGUI
	const std::vector<DataIssue> issues = WeaponSerializer::ValidateBullet(entry.data);
	if (DrawEntryHeader(bullets_, entry, EditorUtil::HasError(issues))) { SaveBullet(entry); }

	// 使っている攻撃(変更はすべてに効く)
	const std::vector<std::string> users = FindBulletUsers(entry.key);
	ImGui::TextDisabled("使っている攻撃: %s", users.empty() ? "(なし)" : Join(users).c_str());
	const AttackList::Entry* attack = attacks_.Selected();
	if (attack && !UsesBullet(attack->data, entry.key)) {
		ImGui::TextColored(EditorUtil::kWarnColor, "試し撃ちの対象「%s」は、この弾を使っていません", attack->data.name.c_str());
	}
	EditorUtil::DrawIssues(issues);
	ImGui::Separator();

	if (ImGui::CollapsingHeader("基本", ImGuiTreeNodeFlags_DefaultOpen)) { BulletFields::DrawBasic(entry.data); }
	if (ImGui::CollapsingHeader("弾の性質", ImGuiTreeNodeFlags_DefaultOpen)) { BulletFields::DrawTraits(entry.data, BulletFields::User::Enemy); }
	if (ImGui::CollapsingHeader("途中変化", ImGuiTreeNodeFlags_DefaultOpen)) { BulletFields::DrawChanges(entry.data.changes); }

	// 操作が終わったタイミングで履歴に積む(ドラッグ・入力中は積まない)
	if (!ImGui::IsAnyItemActive()) { bullets_.Commit(entry); }
#endif
}

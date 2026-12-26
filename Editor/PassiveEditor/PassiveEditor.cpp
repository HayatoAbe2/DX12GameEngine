#include "PassiveEditor.h"
#include "GameCommon.h"
#include "Data/PassiveSerializer.h"
#include "Objects/Item/Passive/PassiveText.h"
#include "Editor/EditorFile.h"
#include <algorithm>
#include <array>
#include <cctype>
#include <format>

#ifdef USE_IMGUI
#include "imgui.h"
#include "imgui_stdlib.h"
#include "Editor/EditorUtil.h"
#include "Editor/ItemTagInput.h"
#endif

namespace {
	// 識別名に使える文字(jsonのキーに使うため)
	bool IsValidName(const std::string& name) {
		if (name.empty()) { return false; }
		return std::all_of(name.begin(), name.end(), [](unsigned char c) {
			return std::isalnum(c) || c == '_';
		});
	}

#ifdef USE_IMGUI
	constexpr float kListWidth = 250.0f;
	constexpr float kIconSize = 64.0f;			// 選んでいる画像
	constexpr float kIconButtonSize = 48.0f;	// 画像の一覧
	constexpr float kDescriptionHeight = 60.0f;
	constexpr float kValueWidthRate = 0.45f;	// 値の欄の幅(残りに名前を出す)

	struct TriggerInfo {
		const char* label;
		const char* note;	// 効果の中心になる場所など
	};
	// PassiveTrigger の順
	constexpr std::array<TriggerInfo, size_t(PassiveTrigger::Count)> kTriggers = { {
		{ "攻撃を受けたとき", "受けた弾の位置から働きます。敵に触れたときのダメージでは発動しません" },
		{ "敵にダメージを与えたとき", "当たった敵の位置から働きます" },
		{ "敵を倒したとき", "倒した敵の位置から働きます" },
		{ "攻撃を回避したとき", "プレイヤーの位置から働きます。回避中に攻撃と重なると発動します" },
		{ "武器を切り替えたとき", "プレイヤーの位置から働きます。武器を拾って入れ替わったときは発動しません" },
	} };

	// 「武器を切り替えたとき」を選んだときに入れる、次に発動できるまでの時間(秒)
	constexpr float kDefaultSwitchInterval = 3.0f;

	// 値1つ分の入力(効果の Fields から呼ばれる)
	void DrawField(const PassiveField& field, float& value) {
		EditorUtil::DragFloat(field.label, &value, field.speed, field.min, field.max);
	}
	void DrawField(const PassiveField& field, int& value) {
		EditorUtil::DragInt(field.label, &value, field.speed, int(field.min), int(field.max));
	}
	void DrawField(const PassiveField& field, Vector4& value) {
		ImGui::ColorEdit4(field.label, &value.x);
	}

	// 効果を種類の一覧から選んで足す。I: 並べる番号
	template <class Variant, size_t I = 0>
	void DrawAddItems(std::vector<Variant>& effects) {
		if constexpr (I < std::variant_size_v<Variant>) {
			using Effect = std::variant_alternative_t<I, Variant>;
			if (ImGui::Selectable(Effect::kLabel)) { effects.push_back(Effect{}); }
			DrawAddItems<Variant, I + 1>(effects);
		}
	}

	// 効果の一覧(値の編集・削除・追加)
	template <class Variant>
	void DrawEffects(std::vector<Variant>& effects) {
		int removeIndex = -1;
		for (int i = 0; i < int(effects.size()); ++i) {
			ImGui::PushID(i);
			std::visit([&](auto& effect) {
				using Effect = std::decay_t<decltype(effect)>;
				ImGui::Bullet();
				ImGui::TextUnformatted(Effect::kLabel);
				ImGui::SameLine();
				if (ImGui::SmallButton("外す")) { removeIndex = i; }
				ImGui::Indent();
				Effect::Fields(effect, [](const PassiveField& field, auto& value) {
					ImGui::PushID(field.key);
					DrawField(field, value);
					ImGui::PopID();
				});
				ImGui::Unindent();
			}, effects[i]);
			ImGui::PopID();
		}
		if (removeIndex >= 0) { effects.erase(effects.begin() + removeIndex); }

		if (ImGui::BeginCombo("##addEffect", "効果を追加")) {
			DrawAddItems(effects);
			ImGui::EndCombo();
		}
	}
#endif
}

PassiveEditor::PassiveEditor() {
	Scan();
}

void PassiveEditor::Update() {
#ifdef USE_IMGUI
	for (const std::string& image : images_) {
		auto& texture = textures_[image];
		if (!texture) { texture = GameContext::GetInstance().Asset().LoadTexture(kPassiveImageDir + image); }
	}
#endif
}

std::string PassiveEditor::Snapshot(const PassiveData& data) {
	return PassiveSerializer::ToJson(data).dump();
}

PassiveEditor::Entry* PassiveEditor::Selected() {
	if (selected_ < 0 || selected_ >= int(entries_.size())) { return nullptr; }
	return &entries_[selected_];
}

void PassiveEditor::Scan() {
	const std::string selectedKey = Selected() ? Selected()->data.key : std::string();
	entries_.clear();
	selected_ = -1;
	images_ = EditorFile::ListFiles(kPassiveImageDir, { ".png" });

	nlohmann::ordered_json root;
	if (!EditorFile::ReadJson(PassiveSerializer::kFilePath, root) || !root.is_object()) {
		status_ = std::string("読み込めませんでした: ") + PassiveSerializer::kFilePath;
		return;
	}

	for (const auto& [key, value] : root.items()) {
		Entry entry;
		entry.data = PassiveSerializer::FromJson(key, nlohmann::json(value));
		entry.history.Reset(Snapshot(entry.data));
		entries_.push_back(std::move(entry));
	}

	for (int i = 0; i < int(entries_.size()); ++i) {
		if (entries_[i].data.key == selectedKey) { selected_ = i; }
	}
}

std::string PassiveEditor::CheckNewKey(const std::string& key) const {
	if (key.empty()) { return "識別名を入力してください"; }
	if (!IsValidName(key)) { return "識別名には英数字と _ だけが使えます"; }
	for (const auto& e : entries_) {
		if (e.data.key == key) { return "同じ識別名のパッシブがあります"; }
	}
	return {};
}

void PassiveEditor::AddNew(const std::string& key) {
	Entry entry;
	entry.data.key = key;
	entry.data.name = key;
	if (!images_.empty()) { entry.data.image = images_.front(); }
	entry.history.Reset(Snapshot(entry.data));
	entry.isNew = true;

	entries_.push_back(std::move(entry));
	selected_ = int(entries_.size()) - 1;
}

void PassiveEditor::Duplicate() {
	const Entry* source = Selected();
	if (!source) { return; }

	std::string key;
	for (int n = 1; n < 1000; ++n) {
		key = source->data.key + "_Copy" + (n > 1 ? std::to_string(n) : "");
		if (CheckNewKey(key).empty()) { break; }
	}

	Entry entry;
	entry.data = source->data;
	entry.data.key = key;
	entry.history.Reset(Snapshot(entry.data));
	entry.isNew = true;

	entries_.push_back(std::move(entry));
	selected_ = int(entries_.size()) - 1;
}

void PassiveEditor::DeleteSelected() {
	Entry* entry = Selected();
	if (!entry) { return; }

	if (!entry->isNew) {
		nlohmann::ordered_json root;
		if (!EditorFile::ReadJson(PassiveSerializer::kFilePath, root) || !root.is_object()) {
			status_ = std::string("削除できませんでした(ファイルを読めません): ") + PassiveSerializer::kFilePath;
			return;
		}
		root.erase(entry->data.key);
		if (!EditorFile::WriteJson(PassiveSerializer::kFilePath, root)) {
			status_ = std::string("削除できませんでした(書き込めません): ") + PassiveSerializer::kFilePath;
			return;
		}
		if (onApplied_) { onApplied_(); }
	}

	status_ = "削除しました: " + entry->data.key;
	entries_.erase(entries_.begin() + selected_);
	selected_ = -1;
}

bool PassiveEditor::Rename(const std::string& newKey) {
	Entry* entry = Selected();
	if (!entry) { return false; }
	const std::string oldKey = entry->data.key;

	// まだファイルに無いなら、メモリ上の名前を変えるだけ
	if (entry->isNew) {
		entry->data.key = newKey;
		status_ = "識別名を変えました: " + oldKey + " → " + newKey;
		return true;
	}

	nlohmann::ordered_json root;
	if (!EditorFile::ReadJson(PassiveSerializer::kFilePath, root) || !root.is_object() || !root.contains(oldKey)) {
		status_ = std::string("識別名を変えられませんでした(ファイルを読めない、または中身が変わっています): ") + PassiveSerializer::kFilePath;
		return false;
	}

	// 並び順(抽選の番号)は保ったまま、識別名だけを変える。編集中の内容は未保存のまま残す
	nlohmann::ordered_json rebuilt = nlohmann::ordered_json::object();
	for (const auto& [key, value] : root.items()) { rebuilt[key == oldKey ? newKey : key] = value; }
	if (!EditorFile::WriteJson(PassiveSerializer::kFilePath, rebuilt)) {
		status_ = std::string("識別名を変えられませんでした(書き込めません): ") + PassiveSerializer::kFilePath;
		return false;
	}

	entry->data.key = newKey;
	status_ = "識別名を変えました: " + oldKey + " → " + newKey;
	if (onApplied_) { onApplied_(); }
	return true;
}

bool PassiveEditor::Save(Entry& entry) {
	// 他のパッシブはそのまま残すため、いったん読み込んでから差し替える(新規は末尾に追加される)
	nlohmann::ordered_json root;
	if (!EditorFile::ReadJson(PassiveSerializer::kFilePath, root) || !root.is_object()) {
		status_ = std::string("保存できませんでした(既存のファイルを読めません): ") + PassiveSerializer::kFilePath;
		return false;
	}

	root[entry.data.key] = PassiveSerializer::ToJson(entry.data);
	if (!EditorFile::WriteJson(PassiveSerializer::kFilePath, root)) {
		status_ = std::string("保存できませんでした(書き込めません): ") + PassiveSerializer::kFilePath;
		return false;
	}

	entry.isNew = false;
	entry.history.Commit(Snapshot(entry.data));
	entry.history.MarkSaved();
	status_ = std::string("保存しました: ") + PassiveSerializer::kFilePath;
	if (onApplied_) { onApplied_(); }
	return true;
}

void PassiveEditor::ApplySnapshot(Entry& entry, const std::string& snapshot) {
	try {
		entry.data = PassiveSerializer::FromJson(entry.data.key, nlohmann::json::parse(snapshot));
	} catch (...) {}
}

std::vector<std::string> PassiveEditor::FindTagUsers(const std::string& tagKey) const {
	std::vector<std::string> users;
	for (const Entry& entry : entries_) {
		if (entry.data.tags.Has(tagKey)) { users.push_back(entry.data.name); }
	}
	return users;
}

void PassiveEditor::ReplaceTags(const ItemTagChanges& changes) {
	for (Entry& entry : entries_) {
		entry.data.tags.Replace(changes);
		entry.history.Transform([&](const std::string& snapshot) {
			PassiveData data = PassiveSerializer::FromJson(entry.data.key, nlohmann::json::parse(snapshot));
			data.tags.Replace(changes);
			return Snapshot(data);
			});
	}
}

void PassiveEditor::Undo(Entry& entry) {
	if (auto snapshot = entry.history.Undo()) { ApplySnapshot(entry, *snapshot); }
}

void PassiveEditor::Redo(Entry& entry) {
	if (auto snapshot = entry.history.Redo()) { ApplySnapshot(entry, *snapshot); }
}

// ----------------------------------------------------------------
// 画面
// ----------------------------------------------------------------

void PassiveEditor::Draw() {
#ifdef USE_IMGUI
	EditorUtil::Window window("パッシブエディタ", ImVec2(860.0f, 640.0f));
	if (!window) { return; }

	ImGui::BeginChild("list", ImVec2(kListWidth, 0.0f), ImGuiChildFlags_Borders);
	DrawList();
	ImGui::EndChild();

	ImGui::SameLine();

	ImGui::BeginChild("editor", ImVec2(0.0f, 0.0f));
	if (Entry* entry = Selected()) {
		DrawEditor(*entry);
	} else {
		ImGui::TextDisabled("左の一覧からパッシブを選んでください");
	}
	ImGui::EndChild();

	DrawPopups();
#endif
}

void PassiveEditor::DrawList() {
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
		const bool dirty = e.history.dirty || e.isNew;
		const std::string label = e.data.name + (dirty ? " *" : "") + "###" + e.data.key;
		// 抽選で出ないものは薄く出す
		if (!e.data.canAppear) { ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled)); }
		if (ImGui::Selectable(label.c_str(), selected_ == i)) { selected_ = i; }
		if (!e.data.canAppear) { ImGui::PopStyleColor(); }
		if (ImGui::IsItemHovered()) { ImGui::SetTooltip("%s%s", e.data.key.c_str(), e.data.canAppear ? "" : "(抽選で出ない)"); }
	}
#endif
}

void PassiveEditor::DrawPopups() {
#ifdef USE_IMGUI
	if (openNewPopup_) { ImGui::OpenPopup("新規のパッシブ"); openNewPopup_ = false; newName_.clear(); }
	if (openDeletePopup_) { ImGui::OpenPopup("パッシブを削除"); openDeletePopup_ = false; }
	if (openRenamePopup_) {
		ImGui::OpenPopup("パッシブの識別名変更");
		openRenamePopup_ = false;
		renameName_ = Selected() ? Selected()->data.key : std::string();
	}

	if (ImGui::BeginPopupModal("新規のパッシブ", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
		ImGui::InputText("識別名(英数字)", &newName_);
		const std::string problem = CheckNewKey(newName_);
		if (!problem.empty()) { ImGui::TextColored(EditorUtil::kErrorColor, "%s", problem.c_str()); }
		ImGui::TextDisabled("ゲームに出る名前は、作成した後に入力します");

		ImGui::BeginDisabled(!problem.empty());
		if (ImGui::Button("作成")) {
			AddNew(newName_);
			ImGui::CloseCurrentPopup();
		}
		ImGui::EndDisabled();
		ImGui::SameLine();
		if (ImGui::Button(EditorUtil::kCancelLabel)) { ImGui::CloseCurrentPopup(); }
		ImGui::EndPopup();
	}

	if (ImGui::BeginPopupModal("パッシブの識別名変更", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
		if (const Entry* e = Selected()) {
			const std::string problem = (renameName_ == e->data.key) ? "今と同じ名前です" : CheckNewKey(renameName_);

			ImGui::Text("「%s」の新しい識別名", e->data.key.c_str());
			ImGui::InputText("識別名(英数字)", &renameName_);
			if (!problem.empty()) { ImGui::TextColored(EditorUtil::kErrorColor, "%s", problem.c_str()); }
			ImGui::TextDisabled("ゲームに出る名前は変わりません");

			ImGui::BeginDisabled(!problem.empty());
			if (ImGui::Button("変更する")) {
				Rename(renameName_);
				ImGui::CloseCurrentPopup();
			}
			ImGui::EndDisabled();
			ImGui::SameLine();
		}
		if (ImGui::Button(EditorUtil::kCancelLabel)) { ImGui::CloseCurrentPopup(); }
		ImGui::EndPopup();
	}

	if (ImGui::BeginPopupModal("パッシブを削除", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
		if (const Entry* e = Selected()) {
			ImGui::Text("「%s」を削除します。", e->data.name.c_str());
			if (!e->isNew) {
				ImGui::TextDisabled("抽選の番号がずれるので、同じシードでも出るアイテムが変わります。");
				ImGui::TextDisabled("出さないだけなら、削除せずに「抽選で出る」を切ってください。");
			}
		}
		if (ImGui::Button("削除する")) {
			DeleteSelected();
			ImGui::CloseCurrentPopup();
		}
		ImGui::SameLine();
		if (ImGui::Button(EditorUtil::kCancelLabel)) { ImGui::CloseCurrentPopup(); }
		ImGui::EndPopup();
	}

	if (EditorUtil::ReloadConfirmPopup(openReloadPopup_)) { Scan(); }
#endif
}

void PassiveEditor::DrawEditor(Entry& entry) {
#ifdef USE_IMGUI
	PassiveData& d = entry.data;

	// Ctrl+Z / Ctrl+Y(文字入力中は除く)
	if (ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) && !ImGui::IsAnyItemActive()) {
		const ImGuiIO& io = ImGui::GetIO();
		if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_Z, false)) {
			if (io.KeyShift) { Redo(entry); } else { Undo(entry); }
		} else if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_Y, false)) {
			Redo(entry);
		}
	}

	const std::vector<DataIssue> issues = PassiveSerializer::Validate(d);
	const bool hasError = EditorUtil::HasError(issues);

	// ---- ヘッダ ----
	ImGui::Text("%s", d.key.c_str());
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

	// ---- テスト用:プレイヤーの足元に出す ----
	if (onSpawn_) {
		const bool needSave = entry.history.dirty || entry.isNew;
		ImGui::BeginDisabled(hasError);
		if (ImGui::Button(needSave ? "保存してプレイヤーの足元に出す" : "プレイヤーの足元に出す")) {
			if (!needSave || Save(entry)) { onSpawn_(d.key); }
		}
		ImGui::EndDisabled();
	}

	EditorUtil::Status(status_);
	EditorUtil::DrawIssues(issues);
	ImGui::Separator();

	// 選んでいるものが変わったら、入力欄の状態を引き継がない
	ImGui::PushID(d.key.c_str());
	ImGui::PushItemWidth(ImGui::GetContentRegionAvail().x * kValueWidthRate);
	if (ImGui::CollapsingHeader("基本", ImGuiTreeNodeFlags_DefaultOpen)) { DrawBasic(d); }
	if (ImGui::CollapsingHeader("いつも働く効果", ImGuiTreeNodeFlags_DefaultOpen)) { DrawAlways(d); }
	if (ImGui::CollapsingHeader("条件で働く効果", ImGuiTreeNodeFlags_DefaultOpen)) { DrawRules(d); }
	ImGui::PopItemWidth();
	ImGui::PopID();

	// 操作が終わったタイミングで履歴に積む(ドラッグ・入力中は積まない)
	if (!ImGui::IsAnyItemActive()) {
		entry.history.Commit(Snapshot(d));
	}
#else
	(void)entry;
#endif
}

void PassiveEditor::DrawBasic(PassiveData& d) {
#ifdef USE_IMGUI
	ImGui::InputText("表示名", &d.name);
	DrawImageSelect(d);
	DrawDescription(d);
	ItemTagInput::Draw(d.tags);
	ImGui::Checkbox("抽選で出る", &d.canAppear);
	if (ImGui::IsItemHovered()) {
		ImGui::SetTooltip("切ると、宝箱・ショップ・部屋の報酬に出なくなります\n(「プレイヤーの足元に出す」では出せます)");
	}
#else
	(void)d;
#endif
}

void PassiveEditor::DrawImageSelect(PassiveData& d) {
#ifdef USE_IMGUI
	auto textureId = [this](const std::string& image) {
		const auto it = textures_.find(image);
		return (it != textures_.end() && it->second) ? (ImTextureID)it->second->GetSRVHandle().ptr : ImTextureID{};
	};

	if (const ImTextureID id = textureId(d.image)) {
		ImGui::Image(id, ImVec2(kIconSize, kIconSize));
	} else {
		ImGui::Dummy(ImVec2(kIconSize, kIconSize));
	}
	ImGui::SameLine();
	if (ImGui::Button("画像を選ぶ")) { ImGui::OpenPopup("画像"); }
	ImGui::SameLine();
	ImGui::TextDisabled("%s", d.image.c_str());

	if (ImGui::BeginPopup("画像")) {
		ImGui::TextDisabled("%s にある png", kPassiveImageDir);
		constexpr int kColumns = 6;
		int shown = 0;
		for (const std::string& image : images_) {
			const ImTextureID id = textureId(image);
			if (!id) { continue; }
			if (shown++ % kColumns != 0) { ImGui::SameLine(); }
			if (ImGui::ImageButton(image.c_str(), id, ImVec2(kIconButtonSize, kIconButtonSize))) {
				d.image = image;
				ImGui::CloseCurrentPopup();
			}
			if (ImGui::IsItemHovered()) { ImGui::SetTooltip("%s", image.c_str()); }
		}
		ImGui::EndPopup();
	}
#else
	(void)d;
#endif
}

void PassiveEditor::DrawDescription(PassiveData& d) {
#ifdef USE_IMGUI
	ImGui::InputTextMultiline("説明", &d.description, ImVec2(ImGui::CalcItemWidth(), kDescriptionHeight));

	// 効果の値を説明文に入れる
	if (ImGui::BeginCombo("##insertValue", "説明の最後に値を入れる")) {
		for (const PassiveText::Value& value : PassiveText::CollectValues(d)) {
			const std::string label = std::format("{}  {{{}}} = {}", value.label, value.key, value.text);
			if (ImGui::Selectable(label.c_str())) { d.description += "{" + value.key + "}"; }
		}
		ImGui::EndCombo();
	}
	if (ImGui::IsItemHovered()) {
		ImGui::SetTooltip("{chance} のように書いた所には、効果の値が入ります\n倍率は {damageRate:diff} のように書くと、100%との差になります(1.3なら30%、0.8なら20%)\n値を変えると、説明の数字も一緒に変わります");
	}
	ImGui::TextDisabled("ゲームでの表示:");
	ImGui::Indent();
	ImGui::TextUnformatted(PassiveText::Format(d).c_str());
	ImGui::Unindent();
#else
	(void)d;
#endif
}

void PassiveEditor::DrawAlways(PassiveData& d) {
#ifdef USE_IMGUI
	ImGui::PushID("always");
	EditorUtil::Note("持っているだけで働きます");
	DrawEffects(d.always);
	ImGui::PopID();
#else
	(void)d;
#endif
}

void PassiveEditor::DrawRules(PassiveData& d) {
#ifdef USE_IMGUI
	int removeIndex = -1;
	for (int i = 0; i < int(d.rules.size()); ++i) {
		PassiveRule& rule = d.rules[i];
		ImGui::PushID(i);
		ImGui::SeparatorText(std::format("条件{}", i + 1).c_str());

		if (ImGui::BeginCombo("いつ", kTriggers[size_t(rule.trigger)].label)) {
			for (size_t t = 0; t < kTriggers.size(); ++t) {
				const bool selected = (rule.trigger == PassiveTrigger(t));
				if (ImGui::Selectable(kTriggers[t].label, selected)) {
					rule.trigger = PassiveTrigger(t);
					// 持ち替えは何度でもできるので、時間が0なら入れておく
					if (rule.trigger == PassiveTrigger::SwitchWeapon && rule.interval <= 0.0f) { rule.interval = kDefaultSwitchInterval; }
				}
				if (selected) { ImGui::SetItemDefaultFocus(); }
			}
			ImGui::EndCombo();
		}
		EditorUtil::Note(kTriggers[size_t(rule.trigger)].note);

		EditorUtil::DragFloat("発動する確率(0~1)", &rule.chance, 0.005f, 0.0f, 1.0f);
		EditorUtil::DragFloat("次に発動できるまでの時間(秒)", &rule.interval, 0.01f, 0.0f, 600.0f);
		// 弾が当たって起きる条件だけに関係する
		if (rule.trigger == PassiveTrigger::DealDamage || rule.trigger == PassiveTrigger::Eliminate) {
			ImGui::Checkbox("パッシブの弾でも発動", &rule.chainFromPassive);
			if (ImGui::IsItemHovered()) {
				ImGui::SetTooltip("パッシブが出した弾や爆発などで当てた・倒したときも発動します(連鎖します)");
			}
		}

		ImGui::Spacing();
		DrawEffects(rule.effects);
		if (ImGui::Button("この条件を削除")) { removeIndex = i; }
		ImGui::PopID();
	}
	if (removeIndex >= 0) { d.rules.erase(d.rules.begin() + removeIndex); }

	ImGui::Separator();
	if (ImGui::Button("条件を追加")) { d.rules.emplace_back(); }
#else
	(void)d;
#endif
}

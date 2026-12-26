#include "ItemTagEditor.h"
#include "Data/ItemTagJson.h"
#include "Editor/EditorFile.h"
#include "Editor/NameReferences.h"
#include <algorithm>
#include <cctype>
#include <cfloat>
#include <format>

#ifdef USE_IMGUI
#include "imgui.h"
#include "imgui_stdlib.h"
#include "Editor/EditorUtil.h"
#endif

namespace {
	// 識別名に使える文字(jsonのキーに使うため)
	bool IsValidKey(const std::string& key) {
		return std::all_of(key.begin(), key.end(), [](unsigned char c) { return std::isalnum(c) || c == '_'; });
	}

#ifdef USE_IMGUI
	// 表の列の幅
	constexpr float kNameWidth = 130.0f;
	constexpr float kKeyWidth = 130.0f;
	constexpr float kUserCountWidth = 60.0f;

	std::string Join(const std::vector<std::string>& names) {
		std::string text;
		for (const std::string& name : names) { text += (text.empty() ? "" : "、") + name; }
		return text;
	}
#endif
}

ItemTagEditor::ItemTagEditor() {
	Reload();
}

void ItemTagEditor::Reload() {
	status_.clear();
	rows_.clear();
	saved_.clear();

	nlohmann::ordered_json root;
	isLoaded_ = EditorFile::ReadJson(ItemTagJson::kFilePath, root) && root.is_object();
	if (!isLoaded_) {
		status_ = std::string("読み込めませんでした: ") + ItemTagJson::kFilePath;
		return;
	}
	saved_ = ItemTagJson::ReadCatalog(root);
	for (const ItemTagData& tag : saved_) { rows_.push_back({ nextId_++, tag.key, tag }); }
}

void ItemTagEditor::Save() {
	std::vector<ItemTagData> tags;
	for (const Row& row : rows_) { tags.push_back(row.data); }

	const ItemTagChanges changes = MakeChanges();
	const NameReferences::Result result = NameReferences::SaveItemTags(ItemTagJson::WriteCatalog(tags), changes);
	if (!result.ok) {
		status_ = "保存できませんでした: " + result.error;
		return;
	}

	saved_ = std::move(tags);
	for (Row& row : rows_) { row.savedKey = row.data.key; }
	status_ = std::string("保存しました: ") + ItemTagJson::kFilePath;
	if (!result.locations.empty()) { status_ += std::format(" と、タグを付けている {} 件", result.locations.size()); }
	if (onSaved_) { onSaved_(changes); }
}

bool ItemTagEditor::IsDirty() const {
	return !std::equal(rows_.begin(), rows_.end(), saved_.begin(), saved_.end(),
		[](const Row& row, const ItemTagData& tag) { return row.data == tag; });
}

std::vector<DataIssue> ItemTagEditor::Validate() const {
	std::vector<DataIssue> issues;
	for (size_t i = 0; i < rows_.size(); ++i) {
		const ItemTagData& tag = rows_[i].data;
		const std::string label = std::format("{}行目: ", i + 1);
		if (tag.name.empty()) { issues.push_back({ true, label + "表示名を入力してください" }); }
		if (tag.key.empty()) {
			issues.push_back({ true, label + "識別名を入力してください" });
		} else if (!IsValidKey(tag.key)) {
			issues.push_back({ true, label + "識別名には英数字と _ だけが使えます" });
		}
		for (size_t k = 0; k < i; ++k) {
			const ItemTagData& other = rows_[k].data;
			if (!tag.key.empty() && tag.key == other.key) { issues.push_back({ true, label + "同じ識別名があります: " + tag.key }); }
			if (!tag.name.empty() && tag.name == other.name) { issues.push_back({ false, label + "同じ表示名があります: " + tag.name }); }
		}
	}
	return issues;
}

ItemTagChanges ItemTagEditor::MakeChanges() const {
	ItemTagChanges changes;
	for (const ItemTagData& tag : saved_) {
		const auto row = std::find_if(rows_.begin(), rows_.end(), [&tag](const Row& r) { return r.savedKey == tag.key; });
		if (row != rows_.end()) {
			if (row->data.key != tag.key) { changes[tag.key] = row->data.key; }
			continue;
		}
		// 消した後に同じ識別名で作り直したときは、付いているタグをそのまま使う
		const bool isRecreated = std::any_of(rows_.begin(), rows_.end(),
			[&tag](const Row& r) { return r.savedKey.empty() && r.data.key == tag.key; });
		if (!isRecreated) { changes[tag.key] = ""; }
	}
	return changes;
}

std::vector<std::string> ItemTagEditor::FindUsers(const std::string& key) const {
	return findUsers_ && !key.empty() ? findUsers_(key) : std::vector<std::string>();
}

// ----------------------------------------------------------------
// 画面
// ----------------------------------------------------------------

void ItemTagEditor::Draw() {
#ifdef USE_IMGUI
	EditorUtil::Window window("タグエディタ", ImVec2(760.0f, 520.0f));
	if (!window) { return; }

	const bool isDirty = IsDirty();
	EditorUtil::FileHeader(ItemTagJson::kFilePath, isDirty);

	const std::vector<DataIssue> issues = Validate();
	if (EditorUtil::SaveButton("保存して反映", !isLoaded_ || EditorUtil::HasError(issues))) { Save(); }
	ImGui::SameLine();
	if (EditorUtil::ReloadButton(isDirty, openReloadPopup_)) { Reload(); }
	ImGui::SameLine();
	if (ImGui::Button("タグを追加")) { rows_.push_back({ nextId_++, "", {} }); }

	EditorUtil::Status(status_);
	DrawTable();
	// 表の行がずれて押し間違えないよう、増減する警告は表の下に出す
	EditorUtil::DrawIssues(issues);
	DrawRemovedTags();
	EditorUtil::Note("識別名を変えて保存すると、付けてある武器とパッシブも一緒に書き換えます。並び順は、武器・パッシブエディタに出る順番です");

	if (EditorUtil::ReloadConfirmPopup(openReloadPopup_)) { Reload(); }
#endif
}

void ItemTagEditor::DrawRemovedTags() const {
#ifdef USE_IMGUI
	const ItemTagChanges changes = MakeChanges();
	ImGui::PushTextWrapPos(0.0f);
	for (const ItemTagData& tag : saved_) {
		const auto change = changes.find(tag.key);
		if (change == changes.end() || !change->second.empty()) { continue; }
		const std::vector<std::string> users = FindUsers(tag.key);
		if (users.empty()) { continue; }
		ImGui::TextColored(EditorUtil::kWarnColor, "保存すると「%s」が次から外れます: %s", tag.name.c_str(), Join(users).c_str());
	}
	ImGui::PopTextWrapPos();
#endif
}

void ItemTagEditor::DrawTable() {
#ifdef USE_IMGUI
	if (!ImGui::BeginTable("tags", 6, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV)) { return; }
	ImGui::TableSetupColumn("並び", ImGuiTableColumnFlags_WidthFixed);
	ImGui::TableSetupColumn("表示名", ImGuiTableColumnFlags_WidthFixed, kNameWidth);
	ImGui::TableSetupColumn("識別名(英数字)", ImGuiTableColumnFlags_WidthFixed, kKeyWidth);
	ImGui::TableSetupColumn("付ける目安", ImGuiTableColumnFlags_WidthStretch);
	ImGui::TableSetupColumn("使用数", ImGuiTableColumnFlags_WidthFixed, kUserCountWidth);
	ImGui::TableSetupColumn("##remove", ImGuiTableColumnFlags_WidthFixed);
	ImGui::TableHeadersRow();

	int swapIndex = -1;		// この行と次の行を入れ替える
	int removeIndex = -1;
	const int count = int(rows_.size());
	for (int i = 0; i < count; ++i) {
		Row& row = rows_[i];
		ImGui::PushID(row.id);
		ImGui::TableNextRow();

		ImGui::TableNextColumn();
		ImGui::BeginDisabled(i == 0);
		if (ImGui::ArrowButton("##up", ImGuiDir_Up)) { swapIndex = i - 1; }
		ImGui::EndDisabled();
		ImGui::SameLine();
		ImGui::BeginDisabled(i == count - 1);
		if (ImGui::ArrowButton("##down", ImGuiDir_Down)) { swapIndex = i; }
		ImGui::EndDisabled();

		auto drawText = [](const char* id, std::string& text) {
			ImGui::TableNextColumn();
			ImGui::SetNextItemWidth(-FLT_MIN);
			ImGui::InputText(id, &text);
			};
		drawText("##name", row.data.name);
		drawText("##key", row.data.key);
		drawText("##note", row.data.note);

		ImGui::TableNextColumn();
		const std::vector<std::string> users = FindUsers(row.savedKey);
		ImGui::Text("%d", int(users.size()));
		if (!users.empty() && ImGui::IsItemHovered()) { ImGui::SetTooltip("%s", Join(users).c_str()); }

		ImGui::TableNextColumn();
		if (ImGui::Button("削除")) { removeIndex = i; }
		ImGui::PopID();
	}
	ImGui::EndTable();

	if (swapIndex >= 0) { std::swap(rows_[swapIndex], rows_[swapIndex + 1]); }
	if (removeIndex >= 0) { rows_.erase(rows_.begin() + removeIndex); }
#endif
}

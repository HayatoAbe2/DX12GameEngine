#pragma once
#ifdef USE_IMGUI
#include "Editor/EditorUtil.h"
#include "Objects/Item/ItemTagCatalog.h"

/// <summary>
/// タグの入力欄(武器エディタとパッシブエディタで共通)
/// </summary>
namespace ItemTagInput {

	// チェックボックスを、幅に入るだけ横に並べる
	inline void Draw(ItemTags& tags) {
		ImGui::PushID("tags");
		ImGui::TextUnformatted("タグ(効果や特徴。いくつでも)");
		const ImGuiStyle& style = ImGui::GetStyle();
		const float right = ImGui::GetCursorScreenPos().x + ImGui::GetContentRegionAvail().x;
		bool isFirst = true;
		for (const ItemTagData& tag : ItemTagCatalog::All()) {
			const float width = ImGui::GetFrameHeight() + style.ItemInnerSpacing.x + ImGui::CalcTextSize(tag.name.c_str()).x;
			if (!isFirst && ImGui::GetItemRectMax().x + style.ItemSpacing.x + width <= right) { ImGui::SameLine(); }
			isFirst = false;

			ImGui::PushID(tag.key.c_str());
			bool enabled = tags.Has(tag.key);
			if (ImGui::Checkbox(tag.name.c_str(), &enabled)) { tags.Set(tag.key, enabled); }
			if (!tag.note.empty() && ImGui::IsItemHovered()) { ImGui::SetTooltip("%s", tag.note.c_str()); }
			ImGui::PopID();
		}

		// 一覧に無いタグ(jsonを直接書き換えたときなど)
		std::string removeKey;
		for (const std::string& key : tags.GetKeys()) {
			if (ItemTagCatalog::Find(key)) { continue; }
			ImGui::PushID(key.c_str());
			ImGui::TextColored(EditorUtil::kWarnColor, "一覧に無いタグ: %s", key.c_str());
			ImGui::SameLine();
			if (ImGui::SmallButton("外す")) { removeKey = key; }
			ImGui::PopID();
		}
		if (!removeKey.empty()) { tags.Set(removeKey, false); }
		ImGui::PopID();
	}
}
#endif

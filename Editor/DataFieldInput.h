#pragma once
#ifdef USE_IMGUI
#include "Data/DataField.h"
#include "Editor/EditorUtil.h"
#include <string>
#include <variant>

/// <summary>
/// 種類を選べるデータ(kLabel と Fields を持つ構造体の variant)の入力欄
/// </summary>
namespace DataFieldInput {

	// ---- 値1つ分(Fields から呼ばれる) ----
	inline void DrawField(const DataField& field, float& value) {
		EditorUtil::DragFloat(field.label, &value, field.speed, field.min, field.max);
	}
	inline void DrawField(const DataField& field, int& value) {
		EditorUtil::DragInt(field.label, &value, field.speed, int(field.min), int(field.max));
	}
	inline void DrawField(const DataField& field, bool& value) {
		ImGui::Checkbox(field.label, &value);
	}
	// 名前は選択肢が要るので、使う側で入力欄を出す
	inline void DrawField(const DataField&, std::string&) {}

	// 今の種類の表示名
	template <class Variant>
	const char* TypeLabel(const Variant& variant) {
		return std::visit([](const auto& value) { return std::decay_t<decltype(value)>::kLabel; }, variant);
	}

	// 種類の一覧。選び直したら、その種類の既定値になる。I: 並べる番号
	template <class Variant, size_t I = 0>
	void DrawTypeItems(Variant& variant) {
		if constexpr (I < std::variant_size_v<Variant>) {
			using Type = std::variant_alternative_t<I, Variant>;
			const bool selected = variant.index() == I;
			if (ImGui::Selectable(Type::kLabel, selected) && !selected) { variant = Type{}; }
			DrawTypeItems<Variant, I + 1>(variant);
		}
	}

	// 種類の選択と、その種類の値
	template <class Variant>
	void Draw(const char* label, Variant& variant) {
		if (ImGui::BeginCombo(label, TypeLabel(variant))) {
			DrawTypeItems(variant);
			ImGui::EndCombo();
		}
		std::visit([](auto& value) {
			std::decay_t<decltype(value)>::Fields(value, [](const DataField& field, auto& v) {
				ImGui::PushID(field.key);
				DrawField(field, v);
				ImGui::PopID();
				});
			}, variant);
	}
}
#endif

#pragma once
#include "Data/DataField.h"
#include "Data/JsonFormat.h"
#include <algorithm>
#include <string>
#include <variant>
#include <Externals/nlohmann/json.hpp>

/// <summary>
/// 種類を選べるデータ(kType と Fields を持つ構造体の variant)とJSONの変換
/// JSONは { "type": 種類の名前, 値... } の形
/// </summary>
namespace DataFieldJson {

	inline constexpr const char* kTypeKey = "type";

	// ---- 値1つ分(Fields から呼ばれる)。無い・型が違うときは元の値のまま ----
	inline void ReadField(const nlohmann::json& j, const DataField& field, float& value) {
		const auto it = j.find(field.key);
		if (it != j.end() && it->is_number()) { value = std::clamp(it->get<float>(), field.min, field.max); }
	}
	inline void ReadField(const nlohmann::json& j, const DataField& field, int& value) {
		const auto it = j.find(field.key);
		if (it != j.end() && it->is_number()) { value = std::clamp(it->get<int>(), int(field.min), int(field.max)); }
	}
	inline void ReadField(const nlohmann::json& j, const DataField& field, bool& value) {
		const auto it = j.find(field.key);
		if (it != j.end() && it->is_boolean()) { value = it->get<bool>(); }
	}
	inline void ReadField(const nlohmann::json& j, const DataField& field, std::string& value) {
		const auto it = j.find(field.key);
		if (it != j.end() && it->is_string()) { value = it->get<std::string>(); }
	}

	inline nlohmann::ordered_json WriteField(float value) { return JsonFloat(value); }
	inline nlohmann::ordered_json WriteField(int value) { return value; }
	inline nlohmann::ordered_json WriteField(bool value) { return value; }
	inline nlohmann::ordered_json WriteField(const std::string& value) { return value; }

	// "type" と同じ名前の種類を、一覧(variant)から探して読み込む。知らない種類なら false。I: 調べる番号
	template <class Variant, size_t I = 0>
	bool Read(const nlohmann::json& j, Variant& out) {
		if constexpr (I < std::variant_size_v<Variant>) {
			using Type = std::variant_alternative_t<I, Variant>;
			const auto type = j.find(kTypeKey);
			if (type == j.end() || !type->is_string()) { return false; }
			if (type->template get<std::string>() == Type::kType) {
				Type value;
				Type::Fields(value, [&j](const DataField& field, auto& v) { ReadField(j, field, v); });
				out = value;
				return true;
			}
			return Read<Variant, I + 1>(j, out);
		} else {
			return false;
		}
	}

	// j に種類の名前と値を書き足す
	template <class Variant>
	void Write(nlohmann::ordered_json& j, const Variant& variant) {
		std::visit([&j](const auto& value) {
			using Type = std::decay_t<decltype(value)>;
			j[kTypeKey] = Type::kType;
			Type::Fields(value, [&j](const DataField& field, const auto& v) { j[field.key] = WriteField(v); });
			}, variant);
	}
}

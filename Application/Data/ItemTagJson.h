#pragma once
#include <string>
#include <vector>
#include <Externals/nlohmann/json.hpp>
#include "Objects/Item/ItemTag.h"

/// <summary>
/// タグの読み書き(武器・パッシブに付いているタグと、種類の一覧)
/// </summary>
namespace ItemTagJson {

	inline constexpr const char* kFilePath = "Resources/Data/Tags/ItemTags.json";	// 種類の一覧
	inline constexpr const char* kKey = "tags";	// 武器・パッシブに付いているタグ

	// ---- 武器・パッシブに付いているタグ ----

	// 親のJSONの "tags" から読み込む(一覧に無い名前も、消えないように残す)
	template <class Json>
	ItemTags Read(const Json& parent) {
		ItemTags tags;
		const auto it = parent.find(kKey);
		if (it == parent.end() || !it->is_array()) { return tags; }
		for (const auto& key : *it) {
			if (key.is_string()) { tags.Set(key.template get<std::string>(), true); }
		}
		return tags;
	}

	// 親のJSONに "tags" を書く(1つも無ければ書かない)
	inline void Write(nlohmann::ordered_json& parent, const ItemTags& tags) {
		if (tags.IsEmpty()) {
			parent.erase(kKey);
			return;
		}
		parent[kKey] = tags.GetKeys();
	}

	// ---- 種類の一覧 ----

	inline std::vector<ItemTagData> ReadCatalog(const nlohmann::ordered_json& root) {
		std::vector<ItemTagData> tags;
		for (const auto& [key, value] : root.items()) {
			if (!value.is_object()) { continue; }
			auto text = [&value](const char* field) {
				const auto it = value.find(field);
				return it != value.end() && it->is_string() ? it->get<std::string>() : std::string();
				};
			tags.push_back({ key, text("name"), text("note") });
		}
		return tags;
	}

	inline nlohmann::ordered_json WriteCatalog(const std::vector<ItemTagData>& tags) {
		nlohmann::ordered_json root = nlohmann::ordered_json::object();
		for (const ItemTagData& tag : tags) {
			nlohmann::ordered_json value = nlohmann::ordered_json::object();
			value["name"] = tag.name;
			value["note"] = tag.note;
			root[tag.key] = std::move(value);
		}
		return root;
	}
}
